// SPDX-License-Identifier: Apache-2.0
#define LOG_TAG "wv_oemcrypto"

#include <errno.h>
#include <log/log.h>
#include <stdlib.h>

#include "oemcrypto_internal.h"

#define CONTEXT_MAX 0x2000

#define EXTRA(p, l) { .buf = (void *)(p), .len = (l), .flags = WV_EXTRA_IN | WV_EXTRA_OUT }

OEMCryptoResult _oecc09(OEMCrypto_SESSION *session)
{
	wv_tci_t m;
	uint32_t id;
	int slot, state;

	if (!wv.initialized || !session) {
		ALOGE("OpenSession: not initialized or no session pointer");
		return OEMCrypto_ERROR_OPEN_SESSION_FAILED;
	}

	pthread_mutex_lock(&wv.lock);

	if (wv.open_sessions == 0) {
		if (wv_secmem_get_drm_state(wv.smem_fd, &state) < 0 ||
		    crypto_dev_lock() < 0 ||
		    wv_secmem_set_drm_state(wv.smem_fd, 1) < 0) {
			ALOGE("OpenSession: preparing secure memory failed");
			pthread_mutex_unlock(&wv.lock);
			return OEMCrypto_ERROR_OPEN_SESSION_FAILED;
		}
	}

	msg_init(&m, WV_CMD_OPEN_SESSION);
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		uint32_t ta = m.ret;

		drm_off();
		pthread_mutex_unlock(&wv.lock);
		return ta == OEMCrypto_ERROR_TOO_MANY_SESSIONS ? ta
							       : OEMCrypto_ERROR_OPEN_SESSION_FAILED;
	}
	wv.open_sessions++;
	id = msg_get32(&m, 0x10);
	*session = id;

	if (wv_slist_add(id) != 0 || (slot = wv_slist_find(id)) < 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_INVALID_SESSION;
	}

	if (!wv.staging[slot])
		wv.staging[slot] = calloc(WV_STAGING_SIZE, 1);
	if (wv.staging[slot] && !wv.staging[WV_SHARED_SLOT])
		wv.staging[WV_SHARED_SLOT] = calloc(WV_STAGING_SIZE, 1);
	if (!wv.staging[slot] || !wv.staging[WV_SHARED_SLOT]) {
		ALOGE("OpenSession: staging buffer allocation failed: %s", strerror(errno));
		free(wv.staging[slot]);
		wv.staging[slot] = NULL;
		wv_slist_del(id);
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_OPEN_SESSION_FAILED;
	}

	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc10(OEMCrypto_SESSION session)
{
	wv_tci_t m;
	int slot;

	if (!wv.initialized) {
		ALOGE("CloseSession: not initialized");
		return OEMCrypto_ERROR_CLOSE_SESSION_FAILED;
	}

	pthread_mutex_lock(&wv.lock);
	if (wv.open_sessions > 0)
		wv.open_sessions--;
	drm_off();

	msg_init(&m, WV_CMD_CLOSE_SESSION);
	msg_put32(&m, 0x4, 4);
	msg_put32(&m, 0xc, session);
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		uint32_t ta = m.ret;

		pthread_mutex_unlock(&wv.lock);
		return ta == OEMCrypto_ERROR_INVALID_SESSION ? ta
							     : OEMCrypto_ERROR_CLOSE_SESSION_FAILED;
	}

	if (wv.open_sessions == 0) {
		free(wv.staging[WV_SHARED_SLOT]);
		wv.staging[WV_SHARED_SLOT] = NULL;
	}

	slot = wv_slist_find(session);
	if (slot < 0) {
		pthread_mutex_unlock(&wv.lock);
		ALOGE("CloseSession: unknown session %u", session);
		return OEMCrypto_ERROR_INVALID_SESSION;
	}
	free(wv.staging[slot]);
	wv.staging[slot] = NULL;
	wv_slist_del(session);
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc14(OEMCrypto_SESSION session, uint32_t *nonce)
{
	wv_tci_t m;

	if (!wv.initialized || !nonce) {
		ALOGE("GenerateNonce: not initialized or no nonce pointer");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, WV_CMD_GENERATE_NONCE);
	msg_put32(&m, 0x4, 4);
	msg_put32(&m, 0xc, session);
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		uint32_t ta = m.ret;

		*nonce = 0;
		pthread_mutex_unlock(&wv.lock);
		return ta == OEMCrypto_ERROR_INVALID_SESSION ? ta
							     : OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	*nonce = msg_get32(&m, 0x10);
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;
}

/*
 * The key derivation contexts travel with one spare byte in front, which the
 * trusted app uses as the KDF counter.
 */
static uint8_t *context_copy(const uint8_t *ctx, size_t len)
{
	uint8_t *p = calloc(len + 1, 1);

	if (p)
		memcpy(p + 1, ctx, len);
	return p;
}

OEMCryptoResult _oecc12(OEMCrypto_SESSION session, const uint8_t *mac_key_context,
			uint32_t mac_key_context_length, const uint8_t *enc_key_context,
			uint32_t enc_key_context_length)
{
	uint8_t *mac, *enc;
	wv_tci_t m;
	OEMCryptoResult res;

	if (!wv.initialized) {
		ALOGE("GenerateDerivedKeys: not initialized");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	if (!mac_key_context || !enc_key_context ||
	    mac_key_context_length > CONTEXT_MAX || enc_key_context_length > CONTEXT_MAX)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	mac = context_copy(mac_key_context, mac_key_context_length);
	enc = context_copy(enc_key_context, enc_key_context_length);
	if (!mac || !enc) {
		free(mac);
		free(enc);
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}

	{
		const wv_extra_t e1 = EXTRA(mac, mac_key_context_length + 1);
		const wv_extra_t e2 = EXTRA(enc, enc_key_context_length + 1);

		pthread_mutex_lock(&wv.lock);
		msg_init(&m, WV_CMD_GENERATE_DERIVED_KEYS);
		msg_put32(&m, 0x8, session);
		res = OEMCrypto_SUCCESS;
		if (wv_tee_call(&m, &e1, &e2, NULL) != 0) {
			res = m.ret;
			if (res != OEMCrypto_ERROR_INVALID_CONTEXT &&
			    res != OEMCrypto_ERROR_INVALID_SESSION)
				res = OEMCrypto_ERROR_UNKNOWN_FAILURE;
		}
		pthread_mutex_unlock(&wv.lock);
	}
	free(mac);
	free(enc);
	return res;
}

OEMCryptoResult _oecc13(OEMCrypto_SESSION session, const uint8_t *message,
			size_t message_length, uint8_t *signature, size_t *signature_length)
{
	const wv_extra_t e1 = EXTRA(message, message_length);
	wv_tci_t m;

	if (!wv.initialized) {
		ALOGE("GenerateSignature: not initialized");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	if (!signature_length)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (*signature_length < 0x20) {
		*signature_length = 0x20;
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}
	if (!message || !message_length || !signature)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, WV_CMD_GENERATE_SIGNATURE);
	msg_put32(&m, 0x8, session);
	msg_put32(&m, 0x34, (uint32_t)*signature_length);
	if (wv_tee_call(&m, &e1, NULL, NULL) != 0) {
		uint32_t ta = m.ret;

		pthread_mutex_unlock(&wv.lock);
		return ta == OEMCrypto_ERROR_INVALID_SESSION ? ta
							     : OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	if (msg_get32(&m, 0x34) != 0x20) {
		pthread_mutex_unlock(&wv.lock);
		ALOGE("GenerateSignature: unexpected signature length %u", msg_get32(&m, 0x34));
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	memcpy(signature, msg_at(&m, 0x14), 0x20);
	*signature_length = 0x20;
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc21(OEMCrypto_SESSION session, const uint8_t *enc_session_key,
			size_t enc_session_key_length, const uint8_t *mac_key_context,
			size_t mac_key_context_length, const uint8_t *enc_key_context,
			size_t enc_key_context_length)
{
	uint8_t *mac, *enc;
	wv_tci_t m;
	OEMCryptoResult res;

	if (!wv.initialized) {
		ALOGE("DeriveKeysFromSessionKey: not initialized");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	if (!enc_session_key || !enc_session_key_length ||
	    mac_key_context_length > CONTEXT_MAX || enc_key_context_length > CONTEXT_MAX)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	mac = context_copy(mac_key_context, mac_key_context_length);
	enc = context_copy(enc_key_context, enc_key_context_length);
	if (!mac || !enc) {
		free(mac);
		free(enc);
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}

	{
		const wv_extra_t e1 = EXTRA(enc_session_key, enc_session_key_length);
		const wv_extra_t e2 = EXTRA(mac, mac_key_context_length + 1);
		const wv_extra_t e3 = EXTRA(enc, enc_key_context_length + 1);

		pthread_mutex_lock(&wv.lock);
		msg_init(&m, WV_CMD_DERIVE_KEYS_FROM_SESSION_KEY);
		msg_put32(&m, 0x8, session);
		wv_tee_call(&m, &e1, &e2, &e3);
		res = m.ret;
		pthread_mutex_unlock(&wv.lock);
	}
	free(mac);
	free(enc);
	return res;
}

static int inside(const uint8_t *msg, size_t msg_len, const void *p, size_t len)
{
	const uint8_t *q = p;

	return q >= msg && len <= msg_len && (size_t)(q - msg) <= msg_len - len;
}

OEMCryptoResult _oecc18(OEMCrypto_SESSION session, const uint8_t *message,
			size_t message_length, const uint8_t *signature, size_t signature_length,
			const uint32_t *unaligned_nonce, const uint8_t *enc_rsa_key,
			size_t enc_rsa_key_length, const uint8_t *enc_rsa_key_iv,
			uint8_t *wrapped_rsa_key, size_t *wrapped_rsa_key_length)
{
	wv_tci_t m;
	uint32_t nonce;

	if (!wv.initialized) {
		ALOGE("RewrapDeviceRSAKey: not initialized");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	if (!message || !signature || !unaligned_nonce || !enc_rsa_key || !enc_rsa_key_iv ||
	    !wrapped_rsa_key_length)
		return OEMCrypto_ERROR_INVALID_CONTEXT;
	if (!wrapped_rsa_key || *wrapped_rsa_key_length < enc_rsa_key_length + 0x51) {
		*wrapped_rsa_key_length = enc_rsa_key_length + 0x51;
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}
	if (!inside(message, message_length, unaligned_nonce, sizeof(uint32_t)) ||
	    !inside(message, message_length, enc_rsa_key, enc_rsa_key_length) ||
	    !inside(message, message_length, enc_rsa_key_iv, 0x10))
		return OEMCrypto_ERROR_SIGNATURE_FAILURE;
	if (enc_rsa_key_length > 0x5cc || signature_length > 0x20)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	{
		const wv_extra_t e1 = EXTRA(message, message_length);
		const wv_extra_t e2 = EXTRA(enc_rsa_key, enc_rsa_key_length);
		const wv_extra_t e3 = EXTRA(wrapped_rsa_key, *wrapped_rsa_key_length);

		memcpy(&nonce, unaligned_nonce, sizeof(nonce));
		pthread_mutex_lock(&wv.lock);
		msg_init(&m, WV_CMD_REWRAP_DEVICE_RSA_KEY);
		msg_put32(&m, 0x8, session);
		memcpy(msg_at(&m, 0x14), signature, signature_length);
		msg_put32(&m, 0x34, (uint32_t)signature_length);
		msg_put32(&m, 0x38, nonce);
		memcpy(msg_at(&m, 0x44), enc_rsa_key_iv, 0x10);
		if (wv_tee_call(&m, &e1, &e2, &e3) != 0) {
			uint32_t ta = m.ret;

			pthread_mutex_unlock(&wv.lock);
			return ta == OEMCrypto_ERROR_INVALID_NONCE ? ta
								   : OEMCrypto_ERROR_UNKNOWN_FAILURE;
		}
		*wrapped_rsa_key_length = msg_get32(&m, 0x58);
		pthread_mutex_unlock(&wv.lock);
	}
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc19(OEMCrypto_SESSION session, const uint8_t *wrapped_rsa_key,
			size_t wrapped_rsa_key_length)
{
	const wv_extra_t e1 = EXTRA(wrapped_rsa_key, wrapped_rsa_key_length);
	wv_tci_t m;
	uint32_t ta;

	if (!wv.initialized) {
		ALOGE("LoadDeviceRSAKey: not initialized");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	if (!wrapped_rsa_key)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, WV_CMD_LOAD_DEVICE_RSA_KEY);
	msg_put32(&m, 0x8, session);
	if (wv_tee_call(&m, &e1, NULL, NULL) == 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);
	return ta == OEMCrypto_ERROR_NOT_IMPLEMENTED ? ta : OEMCrypto_ERROR_UNKNOWN_FAILURE;
}
