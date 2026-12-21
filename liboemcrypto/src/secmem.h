/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

#include <stddef.h>
#include <stdint.h>

/* A physically contiguous buffer from the crypto heap, mapped for the CPU. */
struct wv_cbuf {
	int fd;
	uint8_t *va;
	uint64_t phys;
	size_t size;
};

int wv_secmem_open(void);
void wv_secmem_close(int fd);
int wv_secmem_fd2phys(int smem_fd, int buf_fd, uint64_t *phys);
int wv_secmem_get_drm_state(int smem_fd, int *state);
int wv_secmem_set_drm_state(int smem_fd, int on);
int wv_secmem_get_crypto_lock(int smem_fd);
int wv_secmem_release_crypto_lock(int smem_fd);

int wv_cbuf_alloc(struct wv_cbuf *b, size_t size);
void wv_cbuf_free(struct wv_cbuf *b);
