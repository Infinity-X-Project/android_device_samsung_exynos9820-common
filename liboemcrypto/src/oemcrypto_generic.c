// SPDX-License-Identifier: Apache-2.0
#define LOG_TAG "wv_oemcrypto"

#include <log/log.h>

#include "oemcrypto_internal.h"

#define EXTRA(p, l) { .buf = (void *)(p), .len = (l), .flags = WV_EXTRA_IN | WV_EXTRA_OUT }

/* The trusted app reports an expired key as 0x2b. */
static OEMCryptoResult generic_result(const wv_tci_t *m)
{
	return m->ret == 0x2b ? OEMCrypto_ERROR_KEY_EXPIRED : m->ret;
}

static OEMCryptoResult generic_crypt(uint32_t cmd, OEMCrypto_SESSION session,
				     const uint8_t *in_buffer, size_t buffer_length,
				     const uint8_t *iv, OEMCrypto_Algorithm algorithm,
				     uint8_t *out_buffer)
{
	const wv_extra_t e1 = EXTRA(in_buffer, buffer_length);
	const wv_extra_t e2 = EXTRA(out_buffer, buffer_length);
	OEMCryptoResult res = OEMCrypto_SUCCESS;
	wv_tci_t m;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (!iv || !in_buffer || !buffer_length || !out_buffer)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, cmd);
	msg_put32(&m, 0x8, session);
	msg_put32(&m, 0xc, (uint32_t)algorithm);
	memcpy(msg_at(&m, 0x10), iv, 0x10);
	msg_put32(&m, 0x28, (uint32_t)buffer_length);
	msg_put32(&m, 0x38, (uint32_t)buffer_length);
	if (wv_tee_call(&m, &e1, &e2, NULL) != 0)
		res = generic_result(&m);
	pthread_mutex_unlock(&wv.lock);
	return res;
}

OEMCryptoResult _oecc24(OEMCrypto_SESSION session, const uint8_t *in_buffer,
			size_t buffer_length, const uint8_t *iv, OEMCrypto_Algorithm algorithm,
			uint8_t *out_buffer)
{
	return generic_crypt(0x1060, session, in_buffer, buffer_length, iv, algorithm,
			     out_buffer);
}

OEMCryptoResult _oecc25(OEMCrypto_SESSION session, const uint8_t *in_buffer,
			size_t buffer_length, const uint8_t *iv, OEMCrypto_Algorithm algorithm,
			uint8_t *out_buffer)
{
	return generic_crypt(0x1070, session, in_buffer, buffer_length, iv, algorithm,
			     out_buffer);
}

OEMCryptoResult _oecc26(OEMCrypto_SESSION session, const uint8_t *in_buffer,
			size_t buffer_length, OEMCrypto_Algorithm algorithm,
			uint8_t *signature, size_t *signature_length)
{
	const wv_extra_t e1 = EXTRA(in_buffer, buffer_length);
	wv_tci_t m;
	uint32_t len;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (!signature_length)
		return OEMCrypto_ERROR_INVALID_CONTEXT;
	if (*signature_length < 0x20) {
		*signature_length = 0x20;
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}
	if (!in_buffer || !buffer_length || !signature)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x1080);
	msg_put32(&m, 0x8, session);
	msg_put32(&m, 0xc, (uint32_t)algorithm);
	msg_put32(&m, 0x5c, (uint32_t)*signature_length);
	if (wv_tee_call(&m, &e1, NULL, NULL) != 0) {
		OEMCryptoResult res = generic_result(&m);

		pthread_mutex_unlock(&wv.lock);
		return res;
	}
	len = msg_get32(&m, 0x5c);
	if (len > 0x20 || len > *signature_length) {
		pthread_mutex_unlock(&wv.lock);
		ALOGE("Generic_Sign: unexpected signature length %u", len);
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	memcpy(signature, msg_at(&m, 0x3c), len);
	*signature_length = len;
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc27(OEMCrypto_SESSION session, const uint8_t *in_buffer,
			size_t buffer_length, OEMCrypto_Algorithm algorithm,
			const uint8_t *signature, size_t signature_length)
{
	const wv_extra_t e1 = EXTRA(in_buffer, buffer_length);
	OEMCryptoResult res = OEMCrypto_SUCCESS;
	wv_tci_t m;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (signature_length != 0x20 || !in_buffer || !buffer_length || !signature)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x1090);
	msg_put32(&m, 0x8, session);
	msg_put32(&m, 0xc, (uint32_t)algorithm);
	memcpy(msg_at(&m, 0x3c), signature, 0x20);
	msg_put32(&m, 0x5c, 0x20);
	if (wv_tee_call(&m, &e1, NULL, NULL) != 0)
		res = generic_result(&m);
	pthread_mutex_unlock(&wv.lock);
	return res;
}
