/*
 * SPDX-License-Identifier: Apache-2.0
 */

#include <hardware/camera_common.h>
#include <hardware/camera3.h>
#include <cstring>

#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <set>

// Query the installed module, not CameraService's already-filtered ID list.
// Metadata-only by default. --open explicitly opens/closes selected IDs only.
// Neither mode configures streams or captures images.
int main(int argc, char **argv) {
  std::set<int> requested;
  const bool testOpen = argc > 1 && std::strcmp(argv[1], "--open") == 0;
  for (int i = testOpen ? 2 : 1; i < argc; ++i) {
    char *end = nullptr;
    errno = 0;
    const long id = strtol(argv[i], &end, 10);
    if (errno != 0 || end == argv[i] || *end != '\0' || id < 0 ||
        id > INT_MAX) {
      fprintf(stderr, "Invalid camera ID: %s\n", argv[i]);
      return EXIT_FAILURE;
    }
    requested.insert(static_cast<int>(id));
  }

  const hw_module_t *raw = nullptr;
  int result = hw_get_module(SEC_CAMERA_HARDWARE_MODULE_ID, &raw);
  if (result != 0)
    result = hw_get_module(CAMERA_HARDWARE_MODULE_ID, &raw);
  if (result != 0 || raw == nullptr) {
    fprintf(stderr, "Cannot load the installed camera module: %d\n", result);
    return EXIT_FAILURE;
  }
  const auto *module = reinterpret_cast<const camera_module_t *>(raw);
  if (module->get_number_of_cameras == nullptr ||
      module->get_camera_info == nullptr) {
    fprintf(stderr, "Camera module is missing required entry points\n");
    return EXIT_FAILURE;
  }
  if (raw->module_api_version >= CAMERA_MODULE_API_VERSION_2_4 &&
      module->init != nullptr) {
    result = module->init();
    if (result != 0) {
      fprintf(stderr, "Camera module initialization failed: %d\n", result);
      return EXIT_FAILURE;
    }
  }

  // Stock HAL open notifies torch state through this required module callback.
  const camera_module_callbacks_t callbacks = {
      .camera_device_status_change = [](const camera_module_callbacks_t *, int, int) {},
      .torch_mode_status_change = [](const camera_module_callbacks_t *, const char *, int) {},
  };
  if (testOpen && module->set_callbacks != nullptr) {
    result = module->set_callbacks(&callbacks);
    if (result != 0) {
      fprintf(stderr, "Cannot install module callbacks: %d\n", result);
      return EXIT_FAILURE;
    }
  }
  setvbuf(stdout, nullptr, _IONBF, 0);

  const int count = module->get_number_of_cameras();
  if (count < 0 || count > 256) {
    fprintf(stderr, "Invalid base camera count: %d\n", count);
    return EXIT_FAILURE;
  }
  printf("Module: %s; API: %#x; base count: %d\n", raw->name,
         raw->module_api_version, count);
  printf(testOpen ? "Explicit open/close test; no streams or images requested.\n" :
                   "Metadata queries only: success does not prove a camera can stream.\n");
  if (!testOpen) for (int id = 0; id < count; ++id)
    requested.insert(id);
  if (testOpen && requested.empty()) {
    fprintf(stderr, "--open requires explicit camera IDs\n");
    return EXIT_FAILURE;
  }
  bool failed = false;
  for (int id : requested) {
    camera_info info{};
    result = module->get_camera_info(id, &info);
    if (result != 0) {
      printf("id=%d result=%d\n", id, result);
      continue;
    }
    printf(
        "id=%d result=0 facing=%d orientation=%d device_api=%#x metadata=%s\n",
        id, info.facing, info.orientation, info.device_version,
        info.static_camera_characteristics != nullptr ? "present" : "absent");
    if (testOpen) {
      hw_device_t *opened = nullptr;
      char idString[24];
      snprintf(idString, sizeof(idString), "%d", id);
      const int openResult = raw->methods->open(raw, idString, &opened);
      printf("id=%d open=%d device=%s\n", id, openResult, opened ? "present" : "absent");
      fflush(stdout);
      failed |= openResult != 0 || opened == nullptr;
      if (opened != nullptr) {
        const int closeResult = opened->close(opened);
        printf("id=%d close=%d\n", id, closeResult);
        failed |= closeResult != 0;
      }
    }

  }
  return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
