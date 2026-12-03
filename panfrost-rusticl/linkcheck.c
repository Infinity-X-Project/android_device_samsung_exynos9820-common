// SPDX-License-Identifier: Apache-2.0
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <dlfcn.h>
#include <link.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <android/log.h>

#define TAG "PanfrostRusticlLinkcheck"
#define LIBDIR "/vendor/lib64/panfrost-rusticl/"
static const char *const libs[] = {
    "libc++_shared.so", "libLLVM.so", "libLLVMSPIRVLib.so",
    "libclang-cpp.so", "libdrm.so", "libOpenCL.so", "libRusticlOpenCL.so",
};
#define COUNT (sizeof(libs) / sizeof(libs[0]))

static int is_private(const char *path, const char *base)
{
    char wanted[PATH_MAX], actual[PATH_MAX], canonical[PATH_MAX];
    int n = snprintf(wanted, sizeof(wanted), "%s%s", LIBDIR, base);
    return n > 0 && (size_t)n < sizeof(wanted) && path &&
        realpath(path, actual) && realpath(wanted, canonical) &&
        !strcmp(actual, canonical);
}

struct inventory { unsigned count[COUNT]; int conflict; };
static int inspect(struct dl_phdr_info *info, size_t size, void *opaque)
{
    (void)size;
    struct inventory *inv = opaque;
    const char *name = info->dlpi_name;
    if (!name || !*name) return 0;
    const char *slash = strrchr(name, '/');
    const char *base = slash ? slash + 1 : name;
    for (size_t i = 0; i < COUNT; ++i) {
        if (strcmp(base, libs[i])) continue;
        if (!is_private(name, base)) {
            inv->conflict = 1;
            __android_log_print(ANDROID_LOG_ERROR, TAG, "Conflicting object: %s", name);
        } else {
            ++inv->count[i];
        }
    }
    return 0;
}

static int symbol(void *handle, const char *name, const char *library)
{
    dlerror();
    void *address = dlsym(handle, name);
    const char *error = dlerror();
    Dl_info origin;
    if (error || !address || !dladdr(address, &origin) ||
        !is_private(origin.dli_fname, library)) {
        __android_log_print(ANDROID_LOG_ERROR, TAG, "Missing/wrong symbol: %s", name);
        return 0;
    }
    return 1;
}

static int expected_domain(void)
{
    char context[128] = {0};
    FILE *f = fopen("/proc/self/attr/current", "r");
    if (!f) return 0;
    size_t n = fread(context, 1, sizeof(context) - 1, f);
    int ok = n > 0 && !ferror(f) && feof(f);
    fclose(f);
    context[strcspn(context, "\n")] = 0;
    return ok && !strcmp(context, "u:r:panfrost_rusticl_linkcheck:s0");
}

int main(void)
{
    // No calls to OpenCL enumeration or GPU APIs. A root/shell run cannot
    // produce the vendor-domain success marker.
    if (getuid() == 0 || geteuid() == 0 || !expected_domain()) {
        __android_log_print(ANDROID_LOG_ERROR, TAG, "Unexpected UID/domain");
        return 1;
    }
    struct inventory before = {0};
    dl_iterate_phdr(inspect, &before);
    if (before.conflict) return 1;
    for (size_t i = 0; i < COUNT; ++i)
        if (before.count[i]) return 1;
    void *loader = dlopen(LIBDIR "libOpenCL.so", RTLD_NOW | RTLD_LOCAL);
    if (!loader) {
        __android_log_print(ANDROID_LOG_ERROR, TAG, "Loader: %s", dlerror());
        return 1;
    }
    void *provider = dlopen(LIBDIR "libRusticlOpenCL.so", RTLD_NOW | RTLD_LOCAL);
    if (!provider) {
        __android_log_print(ANDROID_LOG_ERROR, TAG, "Provider: %s", dlerror());
        return 1;
    }
    struct inventory after = {0};
    dl_iterate_phdr(inspect, &after);
    if (after.conflict) return 1;
    for (size_t i = 0; i < COUNT; ++i) {
        if (after.count[i] != 1) {
            __android_log_print(ANDROID_LOG_ERROR, TAG, "Missing/duplicate: %s", libs[i]);
            return 1;
        }
    }
#define TOF_SYMBOL(name) if (!symbol(loader, #name, "libOpenCL.so")) return 1;
#include "required-symbols.h"
#undef TOF_SYMBOL
    if (!symbol(provider, "clIcdGetPlatformIDsKHR", "libRusticlOpenCL.so") ||
        !symbol(provider, "clGetPlatformInfo", "libRusticlOpenCL.so") ||
        !symbol(provider, "clGetExtensionFunctionAddress", "libRusticlOpenCL.so"))
        return 1;
    // Keep handles until process exit. No inference about GPU or camera safety.
    __android_log_print(ANDROID_LOG_INFO, TAG, "RUSTICL_VENDOR_LINK_ONLY_PASSED");
    return 0;
}
