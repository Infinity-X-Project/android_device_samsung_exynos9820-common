// SPDX-License-Identifier: Apache-2.0
#define LOG_TAG "wv_oemcrypto"

#include <errno.h>
#include <fcntl.h>
#include <linux/dma-heap.h>
#include <log/log.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#include "secmem.h"

#define SECMEM_DEV "/dev/s5p-smem"
#define CRYPTO_HEAP "/dev/dma_heap/crypto"

/* include/soc/samsung/secmem.h of the Exynos 9820 kernels */
struct secfd_info {
	int fd;
	unsigned long phys;
};

#define SECMEM_IOC_SET_DRM_ONOFF	_IOWR('S', 2, int)
#define SECMEM_IOC_GET_DRM_ONOFF	_IOWR('S', 3, int)
#define SECMEM_IOC_GET_CRYPTO_LOCK	_IOR('S', 4, int)
#define SECMEM_IOC_RELEASE_CRYPTO_LOCK	_IOR('S', 5, int)
#define SECMEM_IOC_GET_FD_PHYS_ADDR	_IOWR('S', 8, struct secfd_info)

int wv_secmem_open(void)
{
	int fd = open(SECMEM_DEV, O_RDWR | O_CLOEXEC);

	if (fd < 0)
		ALOGE("open %s failed: %s", SECMEM_DEV, strerror(errno));
	return fd;
}

void wv_secmem_close(int fd)
{
	if (fd >= 0 && close(fd) < 0)
		ALOGE("close %s (fd %d) failed: %s", SECMEM_DEV, fd, strerror(errno));
}

int wv_secmem_fd2phys(int smem_fd, int buf_fd, uint64_t *phys)
{
	struct secfd_info info = { .fd = buf_fd, .phys = 0 };

	if (smem_fd < 0 || !phys)
		return -1;
	if (ioctl(smem_fd, SECMEM_IOC_GET_FD_PHYS_ADDR, &info) < 0) {
		ALOGE("fd2phys(%d) failed: %s", buf_fd, strerror(errno));
		return -1;
	}
	*phys = info.phys;
	return 0;
}

int wv_secmem_get_drm_state(int smem_fd, int *state)
{
	if (smem_fd < 0 || !state)
		return -1;
	*state = 0;
	if (ioctl(smem_fd, SECMEM_IOC_GET_DRM_ONOFF, state) < 0) {
		ALOGE("get drm state failed: %s", strerror(errno));
		return -1;
	}
	return 0;
}

int wv_secmem_set_drm_state(int smem_fd, int on)
{
	int val = on;

	if (smem_fd < 0 || (unsigned int)on > 1)
		return -1;
	if (ioctl(smem_fd, SECMEM_IOC_SET_DRM_ONOFF, &val) < 0) {
		ALOGE("set drm state %d failed: %s", on, strerror(errno));
		return -1;
	}
	return 0;
}

int wv_secmem_get_crypto_lock(int smem_fd)
{
	if (smem_fd < 0)
		return -1;
	if (ioctl(smem_fd, SECMEM_IOC_GET_CRYPTO_LOCK) < 0) {
		ALOGE("get crypto lock failed: %s", strerror(errno));
		return -1;
	}
	return 0;
}

int wv_secmem_release_crypto_lock(int smem_fd)
{
	if (smem_fd < 0)
		return -1;
	if (ioctl(smem_fd, SECMEM_IOC_RELEASE_CRYPTO_LOCK) < 0) {
		ALOGE("release crypto lock failed: %s", strerror(errno));
		return -1;
	}
	return 0;
}

int wv_cbuf_alloc(struct wv_cbuf *b, size_t size)
{
	struct dma_heap_allocation_data alloc = {
		.len = size,
		.fd_flags = O_RDWR | O_CLOEXEC,
	};
	int heap, smem;

	memset(b, 0, sizeof(*b));
	b->fd = -1;

	heap = open(CRYPTO_HEAP, O_RDONLY | O_CLOEXEC);
	if (heap < 0) {
		ALOGE("open %s failed: %s", CRYPTO_HEAP, strerror(errno));
		return -1;
	}
	if (ioctl(heap, DMA_HEAP_IOCTL_ALLOC, &alloc) < 0) {
		ALOGE("crypto heap alloc of %zu bytes failed: %s", size, strerror(errno));
		close(heap);
		return -1;
	}
	close(heap);
	b->fd = (int)alloc.fd;
	b->size = size;

	b->va = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, b->fd, 0);
	if (b->va == MAP_FAILED) {
		ALOGE("mmap of the crypto buffer failed: %s", strerror(errno));
		b->va = NULL;
		goto err;
	}

	smem = wv_secmem_open();
	if (smem < 0)
		goto err;
	if (wv_secmem_fd2phys(smem, b->fd, &b->phys) < 0) {
		wv_secmem_close(smem);
		goto err;
	}
	wv_secmem_close(smem);

	memset(b->va, 0, size);
	return 0;

err:
	wv_cbuf_free(b);
	return -1;
}

void wv_cbuf_free(struct wv_cbuf *b)
{
	if (b->va) {
		memset(b->va, 0, b->size);
		munmap(b->va, b->size);
	}
	if (b->fd >= 0)
		close(b->fd);
	memset(b, 0, sizeof(*b));
	b->fd = -1;
}
