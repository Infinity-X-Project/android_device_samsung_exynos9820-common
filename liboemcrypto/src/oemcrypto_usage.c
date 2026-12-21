// SPDX-License-Identifier: Apache-2.0
/* Usage table (v13 and later): the CDM stores the header and the entries. */
#define LOG_TAG "wv_oemcrypto"

#include <log/log.h>

#include "oemcrypto_internal.h"

#define HEADER_MAX 0x9a0
#define ENTRY_MAX 0x1a0

static OEMCryptoResult usage_generation_result(uint32_t ta)
{
	if (ta == 0x30)
		return OEMCrypto_WARNING_GENERATION_SKEW;
	if (ta == 0x2f)
		return OEMCrypto_ERROR_GENERATION_SKEW;
	return OEMCrypto_ERROR_UNKNOWN_FAILURE;
}

OEMCryptoResult _oecc61(uint8_t *header_buffer, size_t *header_buffer_length)
{
	wv_tci_t m;

	if (!wv.initialized || !header_buffer_length)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (*header_buffer_length < HEADER_MAX || !header_buffer) {
		*header_buffer_length = HEADER_MAX;
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}
	{
		const wv_extra_t e1 = { header_buffer, *header_buffer_length,
					WV_EXTRA_IN | WV_EXTRA_OUT };

		pthread_mutex_lock(&wv.lock);
		msg_init(&m, 0x2001);
		msg_put32(&m, 0x10, (uint32_t)*header_buffer_length);
		if (wv_tee_call(&m, &e1, NULL, NULL) != 0) {
			pthread_mutex_unlock(&wv.lock);
			return OEMCrypto_ERROR_UNKNOWN_FAILURE;
		}
		*header_buffer_length = msg_get32(&m, 0x10);
		pthread_mutex_unlock(&wv.lock);
	}
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc62(const uint8_t *buffer, size_t buffer_length)
{
	const wv_extra_t e1 = { (void *)buffer, buffer_length, WV_EXTRA_IN };
	wv_tci_t m;
	uint32_t ta;

	if (!wv.initialized || !buffer || buffer_length > HEADER_MAX)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x2003);
	msg_put32(&m, 0x10, (uint32_t)buffer_length);
	if (wv_tee_call(&m, &e1, NULL, NULL) == 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);
	return usage_generation_result(ta);
}

OEMCryptoResult _oecc63(OEMCrypto_SESSION session, uint32_t *usage_entry_number)
{
	wv_tci_t m;
	uint32_t ta;

	if (!wv.initialized || !usage_entry_number)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x2002);
	msg_put32(&m, 0x8, session);
	if (wv_tee_call(&m, NULL, NULL, NULL) == 0) {
		*usage_entry_number = msg_get32(&m, 0xc);
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);
	return ta == 0x34 ? OEMCrypto_ERROR_INSUFFICIENT_RESOURCES
			  : OEMCrypto_ERROR_UNKNOWN_FAILURE;
}

OEMCryptoResult _oecc64(OEMCrypto_SESSION session, uint32_t usage_entry_number,
			const uint8_t *buffer, size_t buffer_length)
{
	const wv_extra_t e1 = { (void *)buffer, buffer_length, WV_EXTRA_IN };
	wv_tci_t m;
	uint32_t ta;

	if (!wv.initialized || !buffer || buffer_length > ENTRY_MAX)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x2004);
	msg_put32(&m, 0x8, session);
	msg_put32(&m, 0xc, usage_entry_number);
	msg_put32(&m, 0x14, (uint32_t)buffer_length);
	if (wv_tee_call(&m, &e1, NULL, NULL) == 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);
	if (ta == OEMCrypto_ERROR_INVALID_SESSION)
		return ta;
	return usage_generation_result(ta);
}

OEMCryptoResult _oecc65(OEMCrypto_SESSION session, uint8_t *header_buffer,
			size_t *header_buffer_length, uint8_t *entry_buffer,
			size_t *entry_buffer_length)
{
	wv_tci_t m;

	if (!wv.initialized || !header_buffer_length || !entry_buffer_length)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (*header_buffer_length < HEADER_MAX || *entry_buffer_length < ENTRY_MAX) {
		*header_buffer_length = HEADER_MAX;
		*entry_buffer_length = ENTRY_MAX;
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}
	if (!header_buffer || !entry_buffer)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	{
		const wv_extra_t e1 = { header_buffer, *header_buffer_length,
					WV_EXTRA_IN | WV_EXTRA_OUT };
		const wv_extra_t e2 = { entry_buffer, *entry_buffer_length,
					WV_EXTRA_IN | WV_EXTRA_OUT };

		pthread_mutex_lock(&wv.lock);
		msg_init(&m, 0x2005);
		msg_put32(&m, 0x8, session);
		msg_put32(&m, 0x10, (uint32_t)*header_buffer_length);
		msg_put32(&m, 0x18, (uint32_t)*entry_buffer_length);
		if (wv_tee_call(&m, &e1, &e2, NULL) != 0) {
			pthread_mutex_unlock(&wv.lock);
			return OEMCrypto_ERROR_UNKNOWN_FAILURE;
		}
		*header_buffer_length = msg_get32(&m, 0x10);
		*entry_buffer_length = msg_get32(&m, 0x18);
		pthread_mutex_unlock(&wv.lock);
	}
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc66(OEMCrypto_SESSION session, const uint8_t *pst, size_t pst_length)
{
	const wv_extra_t e1 = { (void *)pst, pst_length, WV_EXTRA_IN };
	wv_tci_t m;
	uint32_t ta;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (!pst || !pst_length)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x2000);
	msg_put32(&m, 0x8, session);
	msg_put32(&m, 0x10, (uint32_t)pst_length);
	if (wv_tee_call(&m, &e1, NULL, NULL) == 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);
	return ta == 0x2e ? OEMCrypto_ERROR_WRONG_PST : OEMCrypto_ERROR_UNKNOWN_FAILURE;
}

OEMCryptoResult _oecc67(uint32_t new_entry_count, uint8_t *header_buffer,
			size_t *header_buffer_length)
{
	wv_tci_t m;
	uint32_t ta;

	if (!wv.initialized || !header_buffer_length)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (*header_buffer_length == 0) {
		*header_buffer_length = HEADER_MAX;
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}
	if (!header_buffer)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	{
		const wv_extra_t e1 = { header_buffer, *header_buffer_length,
					WV_EXTRA_IN | WV_EXTRA_OUT };

		pthread_mutex_lock(&wv.lock);
		msg_init(&m, 0x2006);
		msg_put32(&m, 0x10, (uint32_t)*header_buffer_length);
		msg_put32(&m, 0x14, new_entry_count);
		if (wv_tee_call(&m, &e1, NULL, NULL) == 0) {
			*header_buffer_length = msg_get32(&m, 0x10);
			pthread_mutex_unlock(&wv.lock);
			return OEMCrypto_SUCCESS;
		}
		ta = m.ret;
		pthread_mutex_unlock(&wv.lock);
	}
	return ta == 0x32 ? OEMCrypto_ERROR_ENTRY_IN_USE : OEMCrypto_ERROR_UNKNOWN_FAILURE;
}

OEMCryptoResult _oecc68(OEMCrypto_SESSION session, uint32_t new_index)
{
	wv_tci_t m;
	uint32_t ta;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x2007);
	msg_put32(&m, 0x8, session);
	msg_put32(&m, 0xc, new_index);
	if (wv_tee_call(&m, NULL, NULL, NULL) == 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);
	return ta == 0x32 ? OEMCrypto_ERROR_ENTRY_IN_USE : OEMCrypto_ERROR_UNKNOWN_FAILURE;
}
