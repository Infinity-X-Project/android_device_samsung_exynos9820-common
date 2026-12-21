/* SPDX-License-Identifier: Apache-2.0 */
#pragma once

#include <pthread.h>
#include <string.h>

#include "oemcrypto_v15.h"
#include "secmem.h"
#include "tee.h"

#define WV_MAX_SESSIONS	64
#define WV_SHARED_SLOT	WV_MAX_SESSIONS	/* one-shot decrypts use slot 64 */
#define WV_STAGING_SIZE	0x600000
#define WV_CBUF_SIZE	0x600000

/* Trusted app command ids (OEMCrypto v15 WVDRM trusted app). */
enum {
	WV_CMD_INIT			= 0x1000,
	WV_CMD_TERMINATE		= 0x1001,
	WV_CMD_INSTALL_KEYBOX		= 0x1002,
	WV_CMD_GET_KEY_DATA		= 0x1003,
	WV_CMD_IS_KEYBOX_VALID		= 0x1004,
	WV_CMD_GET_RANDOM		= 0x1005,
	WV_CMD_GET_DEVICE_ID		= 0x1006,
	WV_CMD_WRAP_KEYBOX		= 0x1007,
	WV_CMD_OPEN_SESSION		= 0x1008,
	WV_CMD_CLOSE_SESSION		= 0x1009,
	WV_CMD_GENERATE_DERIVED_KEYS	= 0x100b,
	WV_CMD_GENERATE_SIGNATURE	= 0x100c,
	WV_CMD_GENERATE_NONCE		= 0x100d,
	WV_CMD_REWRAP_DEVICE_RSA_KEY	= 0x1020,
	WV_CMD_LOAD_DEVICE_RSA_KEY	= 0x1030,
	WV_CMD_DERIVE_KEYS_FROM_SESSION_KEY = 0x1050,
	WV_CMD_DELETE_USAGE_TABLE	= 0x10f0,
	WV_CMD_COPY_BUFFER		= 0x1103,
	WV_CMD_DECRYPT_CENC		= 0x110a,
};

struct wv_state {
	pthread_mutex_t lock;		/* serialises every entry point */
	int initialized;
	int smem_fd;
	int crypto_locks;
	unsigned int open_sessions;
	uint32_t slist[WV_MAX_SESSIONS];	/* session ids, 0 = free */
	uint8_t *staging[WV_MAX_SESSIONS + 1];
	unsigned int cur_slot;
	struct wv_cbuf cin;		/* decrypt input, physically contiguous */
	struct wv_cbuf cout;		/* decrypt clear output */
};

extern struct wv_state wv;

static inline void msg_put32(wv_tci_t *m, size_t off, uint32_t v)
{
	memcpy((uint8_t *)m + off, &v, sizeof(v));
}

static inline void msg_put64(wv_tci_t *m, size_t off, uint64_t v)
{
	memcpy((uint8_t *)m + off, &v, sizeof(v));
}

static inline uint32_t msg_get32(const wv_tci_t *m, size_t off)
{
	uint32_t v;

	memcpy(&v, (const uint8_t *)m + off, sizeof(v));
	return v;
}

static inline uint8_t *msg_at(wv_tci_t *m, size_t off)
{
	return (uint8_t *)m + off;
}

static inline void msg_init(wv_tci_t *m, uint32_t cmd)
{
	memset(m, 0, sizeof(*m));
	m->cmd = cmd;
}

int wv_slist_add(uint32_t session);
int wv_slist_del(uint32_t session);
int wv_slist_find(uint32_t session);
int crypto_dev_lock(void);
int crypto_dev_unlock(void);
void drm_off(void);
