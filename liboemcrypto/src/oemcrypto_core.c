// SPDX-License-Identifier: Apache-2.0
/*
 * OEMCrypto v15 for the Exynos 9820 WVDRM trusted app, built for 64-bit
 * processes. Each entry point follows the stock S10 (G97xF) 32-bit library:
 * same trusted app commands, message layout and result codes.
 */
#define LOG_TAG "wv_oemcrypto"

#include <errno.h>
#include <log/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "oemcrypto_internal.h"

#define KEYBOX_SIZE 0xa8

struct wv_state wv = {
	.lock = PTHREAD_MUTEX_INITIALIZER,
	.smem_fd = -1,
	.cin = { .fd = -1 },
	.cout = { .fd = -1 },
};

/* The ROM copies the keybox to the vendor efs at boot; the stock paths follow. */
static const char *const keybox_paths[] = {
	"/mnt/vendor/efs/wv.keys",
	"/efs/wv.keys",
	"/efs/cpk/wv.keys",
};

int wv_slist_add(uint32_t session)
{
	int i;

	for (i = 0; i < WV_MAX_SESSIONS; i++) {
		if (wv.slist[i] == 0) {
			wv.slist[i] = session;
			return 0;
		}
	}
	ALOGE("session list full");
	return -1;
}

int wv_slist_del(uint32_t session)
{
	int i;

	for (i = 0; i < WV_MAX_SESSIONS; i++) {
		if (wv.slist[i] == session) {
			wv.slist[i] = 0;
			return 0;
		}
	}
	ALOGE("session %u not in the list", session);
	return -1;
}

int wv_slist_find(uint32_t session)
{
	int i;

	for (i = 0; i < WV_MAX_SESSIONS; i++)
		if (wv.slist[i] == session)
			return i;
	return -1;
}

int crypto_dev_lock(void)
{
	if (wv_secmem_get_crypto_lock(wv.smem_fd) < 0)
		return -2;
	wv.crypto_locks++;
	return 0;
}

int crypto_dev_unlock(void)
{
	if (wv.crypto_locks > 0) {
		if (wv_secmem_release_crypto_lock(wv.smem_fd) < 0)
			return -3;
		wv.crypto_locks--;
	}
	return 0;
}

/* Undo what the first OpenSession set up: crypto lock and DRM state. */
void drm_off(void)
{
	if (crypto_dev_unlock() < 0)
		ALOGE("crypto_dev_unlock failed");
	else if (wv_secmem_set_drm_state(wv.smem_fd, 0) < 0)
		ALOGE("turning the DRM state off failed");
}

static void free_staging(void)
{
	int i;

	for (i = 0; i <= WV_MAX_SESSIONS; i++) {
		free(wv.staging[i]);
		wv.staging[i] = NULL;
	}
}

static int read_keybox(uint8_t kb[KEYBOX_SIZE])
{
	size_t i;

	for (i = 0; i < sizeof(keybox_paths) / sizeof(keybox_paths[0]); i++) {
		FILE *f;
		size_t n;

		if (access(keybox_paths[i], R_OK) != 0)
			continue;
		f = fopen(keybox_paths[i], "rbe");
		if (!f) {
			ALOGE("open %s failed: %s", keybox_paths[i], strerror(errno));
			continue;
		}
		n = fread(kb, 1, KEYBOX_SIZE, f);
		fclose(f);
		if (n == KEYBOX_SIZE)
			return 0;
		ALOGE("%s: short keybox (%zu bytes)", keybox_paths[i], n);
	}
	return -1;
}

static void init_cleanup(void)
{
	wv_cbuf_free(&wv.cin);
	wv_cbuf_free(&wv.cout);
	if (wv.smem_fd >= 0) {
		wv_secmem_close(wv.smem_fd);
		wv.smem_fd = -1;
	}
	if (wv_tee_connected())
		wv_tee_close();
}

OEMCryptoResult _oecc01(void)
{
	uint8_t kb[KEYBOX_SIZE];
	wv_tci_t m;

	if (wv.initialized) {
		ALOGE("Initialize: already initialized");
		return OEMCrypto_SUCCESS;
	}

	pthread_mutex_lock(&wv.lock);

	if (wv_cbuf_alloc(&wv.cin, WV_CBUF_SIZE) < 0 ||
	    wv_cbuf_alloc(&wv.cout, WV_CBUF_SIZE) < 0) {
		ALOGE("Initialize: crypto buffers unavailable");
		goto fail;
	}

	wv.smem_fd = wv_secmem_open();
	if (wv.smem_fd < 0)
		goto fail;

	if (wv_tee_open() != 0)
		goto fail;

	msg_init(&m, WV_CMD_INIT);
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		ALOGE("Initialize: trusted app init failed");
		goto fail;
	}

	/*
	 * The stock library carries on without a keybox file: the trusted app
	 * then reports the keybox as invalid and the CDM falls back to L3.
	 */
	if (read_keybox(kb) == 0) {
		msg_init(&m, WV_CMD_INSTALL_KEYBOX);
		msg_put32(&m, 0x4, KEYBOX_SIZE);
		memcpy(msg_at(&m, 0xc), kb, KEYBOX_SIZE);
		memset(kb, 0, sizeof(kb));
		if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
			memset(&m, 0, sizeof(m));
			ALOGE("Initialize: loading the keybox failed");
			goto fail;
		}
		memset(&m, 0, sizeof(m));
	} else {
		ALOGE("Initialize: no keybox file");
	}

	wv.initialized = 1;
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;

fail:
	init_cleanup();
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_ERROR_INIT_FAILED;
}

OEMCryptoResult _oecc02(void)
{
	wv_tci_t m;
	int ret;

	if (!wv.initialized) {
		ALOGE("Terminate: not initialized");
		return OEMCrypto_ERROR_TERMINATE_FAILED;
	}

	pthread_mutex_lock(&wv.lock);
	wv_cbuf_free(&wv.cin);
	wv_cbuf_free(&wv.cout);
	msg_init(&m, WV_CMD_TERMINATE);
	ret = wv_tee_call(&m, NULL, NULL, NULL);
	wv_tee_close();
	if (wv.smem_fd >= 0) {
		wv_secmem_close(wv.smem_fd);
		wv.smem_fd = -1;
	}
	free_staging();
	memset(wv.slist, 0, sizeof(wv.slist));
	wv.open_sessions = 0;
	wv.crypto_locks = 0;
	wv.initialized = 0;
	pthread_mutex_unlock(&wv.lock);

	return ret != 0 ? 1 : OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc03(const uint8_t *rot, size_t rotLength)
{
	wv_tci_t m;
	int ret;

	if (!wv.initialized || !rot || rotLength != KEYBOX_SIZE) {
		ALOGE("InstallKeybox: not initialized or bad keybox");
		return OEMCrypto_ERROR_WRITE_KEYBOX;
	}

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, WV_CMD_INSTALL_KEYBOX);
	msg_put32(&m, 0x4, KEYBOX_SIZE);
	memcpy(msg_at(&m, 0xc), rot, KEYBOX_SIZE);
	ret = wv_tee_call(&m, NULL, NULL, NULL);
	memset(&m, 0, sizeof(m));
	pthread_mutex_unlock(&wv.lock);

	return ret == 0 ? OEMCrypto_SUCCESS : OEMCrypto_ERROR_WRITE_KEYBOX;
}

/* Shared by GetKeyData and GetDeviceID: length at +0x8, data at +0x10. */
static OEMCryptoResult copy_reply(wv_tci_t *m, uint8_t *out, size_t *out_len)
{
	uint32_t len = msg_get32(m, 0x8);

	if (len > WV_TCI_SIZE - 0x10 || len > *out_len)
		return OEMCrypto_ERROR_SHORT_BUFFER;
	memcpy(out, msg_at(m, 0x10), len);
	memset(out + len, 0, *out_len - len);
	*out_len = len;
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc04(uint8_t *keyData, size_t *keyDataLength)
{
	OEMCryptoResult res;
	wv_tci_t m;

	if (!wv.initialized) {
		ALOGE("GetKeyData: not initialized");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	if (!keyData || !keyDataLength)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (*keyDataLength < 0x48) {
		*keyDataLength = 0x10;	/* what the stock library reports */
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, WV_CMD_GET_KEY_DATA);
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		pthread_mutex_unlock(&wv.lock);
		ALOGE("GetKeyData failed");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	res = copy_reply(&m, keyData, keyDataLength);
	memset(&m, 0, sizeof(m));
	pthread_mutex_unlock(&wv.lock);
	return res;
}

OEMCryptoResult _oecc05(void)
{
	wv_tci_t m;
	uint32_t ta;

	if (!wv.initialized) {
		ALOGE("IsKeyboxValid: not initialized");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, WV_CMD_IS_KEYBOX_VALID);
	if (wv_tee_call(&m, NULL, NULL, NULL) == 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);

	if (ta == 0 || ta == OEMCrypto_ERROR_BAD_CRC || ta == OEMCrypto_ERROR_BAD_MAGIC)
		return ta;
	return OEMCrypto_ERROR_UNKNOWN_FAILURE;
}

OEMCryptoResult _oecc06(uint8_t *randomData, size_t dataLength)
{
	const size_t chunk_max = WV_TCI_SIZE - 0x10;
	size_t done = 0;
	wv_tci_t m;

	if (!wv.initialized) {
		ALOGE("GetRandom: not initialized");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	if (!randomData || !dataLength)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	while (done < dataLength) {
		size_t n = dataLength - done;

		if (n > chunk_max)
			n = chunk_max;
		msg_init(&m, WV_CMD_GET_RANDOM);
		msg_put32(&m, 0x8, (uint32_t)n);
		if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
			pthread_mutex_unlock(&wv.lock);
			ALOGE("GetRandom failed");
			return OEMCrypto_ERROR_UNKNOWN_FAILURE;
		}
		if (msg_get32(&m, 0x8) != n) {
			pthread_mutex_unlock(&wv.lock);
			return OEMCrypto_ERROR_RNG_FAILED;
		}
		memcpy(randomData + done, msg_at(&m, 0x10), n);
		done += n;
	}
	memset(&m, 0, sizeof(m));
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc07(uint8_t *deviceID, size_t *idLength)
{
	OEMCryptoResult res;
	wv_tci_t m;

	if (!wv.initialized) {
		ALOGE("GetDeviceID: not initialized");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	if (!idLength)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (*idLength < 0x20) {
		*idLength = 0x20;
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}
	if (!deviceID)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, WV_CMD_GET_DEVICE_ID);
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		pthread_mutex_unlock(&wv.lock);
		ALOGE("GetDeviceID failed");
		return OEMCrypto_ERROR_NO_DEVICEID;
	}
	res = copy_reply(&m, deviceID, idLength);
	memset(&m, 0, sizeof(m));
	pthread_mutex_unlock(&wv.lock);
	return res;
}

OEMCryptoResult _oecc08(const uint8_t *rot, size_t rotLength, uint8_t *wrappedRot,
			size_t *wrappedRotLength, const uint8_t *transportKey,
			size_t transportKeyLength)
{
	wv_tci_t m;
	uint32_t len;

	if (!wv.initialized) {
		ALOGE("WrapKeybox: not initialized");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	if (!rot || rotLength != 0x80 || transportKey || transportKeyLength || !wrappedRotLength)
		return OEMCrypto_ERROR_WRAP_KEYBOX;
	if (!wrappedRot || *wrappedRotLength < KEYBOX_SIZE) {
		*wrappedRotLength = KEYBOX_SIZE;
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, WV_CMD_WRAP_KEYBOX);
	msg_put32(&m, 0x4, 0x80);
	memcpy(msg_at(&m, 0xc), rot, 0x80);
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		memset(&m, 0, sizeof(m));
		pthread_mutex_unlock(&wv.lock);
		ALOGE("WrapKeybox failed");
		return OEMCrypto_ERROR_WRAP_KEYBOX;
	}
	len = msg_get32(&m, 0x8);
	if (len > WV_TCI_SIZE - 0x10 || len > *wrappedRotLength) {
		memset(&m, 0, sizeof(m));
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}
	memcpy(wrappedRot, msg_at(&m, 0x10), len);
	*wrappedRotLength = len;
	memset(&m, 0, sizeof(m));
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;
}
