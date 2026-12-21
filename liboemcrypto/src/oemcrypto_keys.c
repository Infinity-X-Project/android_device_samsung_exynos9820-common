// SPDX-License-Identifier: Apache-2.0
/*
 * License key loading. The trusted app takes the substrings of the signed
 * message as 32-bit (offset, length) pairs; the CDM's 64-bit structures are
 * converted here.
 */
#define LOG_TAG "wv_oemcrypto"

#include <log/log.h>

#include "oemcrypto_internal.h"

#define SIGNATURE_MAX 0x20

#define LOADKEYS_MAX_KEYS ((0x544 - 0x44) / 0x28)
#define REFRESH_MAX_KEYS ((WV_TCI_SIZE - 0x34) / 0x18)
#define ENTITLED_MAX_KEYS ((0x40c - 0xc) / 0x20)

/* A substring must be non-empty unless empty_ok, and lie inside the message. */
static int sub_ok(size_t msg_len, OEMCrypto_Substring s, int empty_ok)
{
	if (s.length == 0)
		return empty_ok;
	return s.offset <= msg_len && s.length <= msg_len - s.offset;
}

static void put_sub(wv_tci_t *m, size_t off, OEMCrypto_Substring s)
{
	msg_put32(m, off, (uint32_t)s.offset);
	msg_put32(m, off + 4, (uint32_t)s.length);
}

OEMCryptoResult _oecc81(OEMCrypto_SESSION session, const uint8_t *content_key_id,
			size_t content_key_id_length, OEMCryptoCipherMode cipher_mode)
{
	wv_tci_t m;
	uint32_t ta;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (!content_key_id || content_key_id_length > 0x10)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x1010);
	msg_put32(&m, 0x8, session);
	memcpy(msg_at(&m, 0xc), content_key_id, content_key_id_length);
	msg_put32(&m, 0x1c, (uint32_t)content_key_id_length);
	msg_put32(&m, 0x20, (uint32_t)cipher_mode);
	if (wv_tee_call(&m, NULL, NULL, NULL) == 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);
	return ta == OEMCrypto_ERROR_NO_CONTENT_KEY ? ta : OEMCrypto_ERROR_UNKNOWN_FAILURE;
}

OEMCryptoResult _oecc83(OEMCrypto_SESSION session, const uint8_t *message, size_t message_length,
			const uint8_t *signature, size_t signature_length,
			OEMCrypto_Substring enc_mac_keys_iv, OEMCrypto_Substring enc_mac_keys,
			size_t num_keys, const OEMCrypto_KeyObject *key_array,
			OEMCrypto_Substring pst, OEMCrypto_Substring srm_restriction_data,
			OEMCrypto_LicenseType license_type)
{
	const wv_extra_t e1 = { (void *)message, message_length, WV_EXTRA_IN | WV_EXTRA_OUT };
	wv_tci_t m;
	uint32_t ta;
	size_t i;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (!num_keys || !message || !message_length || !signature || !signature_length ||
	    !key_array || signature_length > SIGNATURE_MAX)
		return OEMCrypto_ERROR_INVALID_CONTEXT;
	if (num_keys > LOADKEYS_MAX_KEYS)
		return OEMCrypto_ERROR_TOO_MANY_KEYS;

	/* MAC keys need their IV, and both must lie inside the message. */
	if (!sub_ok(message_length, enc_mac_keys, 1))
		return OEMCrypto_ERROR_INVALID_CONTEXT;
	if (enc_mac_keys_iv.length) {
		if (!sub_ok(message_length, enc_mac_keys_iv, 0))
			return OEMCrypto_ERROR_INVALID_CONTEXT;
	} else if (enc_mac_keys.length) {
		return OEMCrypto_ERROR_INVALID_CONTEXT;
	}
	if (!sub_ok(message_length, pst, 1) || !sub_ok(message_length, srm_restriction_data, 1))
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	for (i = 0; i < num_keys; i++) {
		const OEMCrypto_KeyObject *k = &key_array[i];

		if (!sub_ok(message_length, k->key_id, 0) ||
		    !sub_ok(message_length, k->key_data, 0) ||
		    !sub_ok(message_length, k->key_data_iv, 0) ||
		    !sub_ok(message_length, k->key_control, 0) ||
		    !sub_ok(message_length, k->key_control_iv, 0))
			return OEMCrypto_ERROR_INVALID_CONTEXT;
	}

	/* The MAC key IV must not be the 16 bytes right before the MAC keys. */
	if (enc_mac_keys.offset >= 0x10 && enc_mac_keys.length) {
		if (enc_mac_keys_iv.offset + 0x10 == enc_mac_keys.offset ||
		    !memcmp(message + enc_mac_keys.offset - 0x10,
			    message + enc_mac_keys_iv.offset, 0x10))
			return OEMCrypto_ERROR_INVALID_CONTEXT;
	}

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x100e);
	msg_put32(&m, 0x8, session);
	memcpy(msg_at(&m, 0xc), signature, signature_length);
	msg_put32(&m, 0x2c, (uint32_t)signature_length);
	if (enc_mac_keys_iv.length && enc_mac_keys.length) {
		put_sub(&m, 0x30, enc_mac_keys_iv);
		put_sub(&m, 0x38, enc_mac_keys);
		msg_put32(&m, 0x544, 1);
	}
	msg_put32(&m, 0x40, (uint32_t)num_keys);
	for (i = 0; i < num_keys; i++) {
		const OEMCrypto_KeyObject *k = &key_array[i];
		size_t off = 0x44 + i * 0x28;

		put_sub(&m, off, k->key_id);
		put_sub(&m, off + 0x08, k->key_data_iv);
		put_sub(&m, off + 0x10, k->key_data);
		put_sub(&m, off + 0x18, k->key_control_iv);
		put_sub(&m, off + 0x20, k->key_control);
	}
	if (pst.length)
		put_sub(&m, 0x548, pst);
	put_sub(&m, 0x550, srm_restriction_data);
	msg_put32(&m, 0x558, (uint32_t)license_type);

	if (wv_tee_call(&m, &e1, NULL, NULL) == 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);

	switch (ta) {
	case OEMCrypto_ERROR_KEYBOX_INVALID:
	case OEMCrypto_ERROR_SIGNATURE_FAILURE:
	case OEMCrypto_ERROR_TOO_MANY_KEYS:
	case OEMCrypto_ERROR_INVALID_SESSION:
	case OEMCrypto_ERROR_INVALID_CONTEXT:
		return ta;
	case 0x31:
		return OEMCrypto_ERROR_MISSING_MASTER;
	default:
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
}

OEMCryptoResult _oecc91(OEMCrypto_SESSION session, const uint8_t *message, size_t message_length,
			const uint8_t *signature, size_t signature_length, size_t num_keys,
			const OEMCrypto_KeyRefreshObject *key_array)
{
	const wv_extra_t e1 = { (void *)message, message_length, WV_EXTRA_IN | WV_EXTRA_OUT };
	static const OEMCrypto_Substring none;
	wv_tci_t m;
	uint32_t ta;
	size_t i;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (!message || !message_length || !signature || !signature_length || !num_keys ||
	    !key_array || signature_length > SIGNATURE_MAX)
		return OEMCrypto_ERROR_INVALID_CONTEXT;
	if (num_keys > REFRESH_MAX_KEYS)
		return OEMCrypto_ERROR_TOO_MANY_KEYS;

	for (i = 0; i < num_keys; i++) {
		if (!sub_ok(message_length, key_array[i].key_id, 1) ||
		    !sub_ok(message_length, key_array[i].key_control, 0) ||
		    !sub_ok(message_length, key_array[i].key_control_iv, 1))
			return OEMCrypto_ERROR_INVALID_CONTEXT;
	}

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x100f);
	msg_put32(&m, 0x8, session);
	memcpy(msg_at(&m, 0xc), signature, signature_length);
	msg_put32(&m, 0x2c, (uint32_t)signature_length);
	msg_put32(&m, 0x30, (uint32_t)num_keys);
	for (i = 0; i < num_keys; i++) {
		const OEMCrypto_KeyRefreshObject *k = &key_array[i];
		size_t off = 0x34 + i * 0x18;

		/* Without a key id the refresh applies to all keys: no IV either. */
		put_sub(&m, off, k->key_id.length ? k->key_id : none);
		put_sub(&m, off + 0x08, k->key_id.length && k->key_control_iv.length ?
					    k->key_control_iv : none);
		put_sub(&m, off + 0x10, k->key_control);
	}

	if (wv_tee_call(&m, &e1, NULL, NULL) == 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);

	switch (ta) {
	case OEMCrypto_ERROR_KEYBOX_INVALID:
	case OEMCrypto_ERROR_INVALID_SESSION:
	case OEMCrypto_ERROR_SIGNATURE_FAILURE:
	case OEMCrypto_ERROR_INVALID_NONCE:
	case OEMCrypto_ERROR_TOO_MANY_KEYS:
	case OEMCrypto_ERROR_INVALID_CONTEXT:
		return ta;
	default:
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
}

OEMCryptoResult _oecc92(OEMCrypto_SESSION session, const uint8_t *message, size_t message_length,
			size_t num_keys, const OEMCrypto_EntitledContentKeyObject *key_array)
{
	const wv_extra_t e1 = { (void *)message, message_length, WV_EXTRA_IN | WV_EXTRA_OUT };
	wv_tci_t m;
	uint32_t ta;
	size_t i;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (!num_keys || !key_array)
		return OEMCrypto_ERROR_INVALID_CONTEXT;
	if (num_keys > ENTITLED_MAX_KEYS)
		return OEMCrypto_ERROR_TOO_MANY_KEYS;

	for (i = 0; i < num_keys; i++) {
		const OEMCrypto_EntitledContentKeyObject *k = &key_array[i];

		if (!sub_ok(message_length, k->entitlement_key_id, 0) ||
		    !sub_ok(message_length, k->content_key_id, 0) ||
		    !sub_ok(message_length, k->content_key_data_iv, 0) ||
		    !sub_ok(message_length, k->content_key_data, 0))
			return OEMCrypto_ERROR_INVALID_CONTEXT;
	}

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x1011);
	msg_put32(&m, 0x8, session);
	for (i = 0; i < num_keys; i++) {
		const OEMCrypto_EntitledContentKeyObject *k = &key_array[i];
		size_t off = 0xc + i * 0x20;

		put_sub(&m, off, k->entitlement_key_id);
		put_sub(&m, off + 0x08, k->content_key_id);
		put_sub(&m, off + 0x10, k->content_key_data_iv);
		put_sub(&m, off + 0x18, k->content_key_data);
	}
	msg_put32(&m, 0x40c, (uint32_t)num_keys);

	if (wv_tee_call(&m, &e1, NULL, NULL) == 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);

	switch (ta) {
	case OEMCrypto_ERROR_KEYBOX_INVALID:
	case OEMCrypto_ERROR_TOO_MANY_KEYS:
	case OEMCrypto_ERROR_INVALID_SESSION:
	case OEMCrypto_ERROR_INVALID_CONTEXT:
		return ta;
	case 0x35:
		return OEMCrypto_KEY_NOT_ENTITLED;
	default:
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
}
