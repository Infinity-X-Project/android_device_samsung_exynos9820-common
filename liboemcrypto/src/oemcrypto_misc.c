// SPDX-License-Identifier: Apache-2.0
#define LOG_TAG "wv_oemcrypto"

#include <log/log.h>

#include "oemcrypto_internal.h"

#define EXTRA(p, l) { .buf = (void *)(p), .len = (l), .flags = WV_EXTRA_IN | WV_EXTRA_OUT }

uint32_t _oecc22(void) { return 15; }
const char *_oecc23(void) { return "L1"; }
bool _oecc29(void) { return true; }
bool _oecc39(void) { return false; }
OEMCrypto_ProvisioningMethod _oecc49(void) { return OEMCrypto_Keybox; }
uint32_t _oecc52(void) { return 1; }	/* RSA 2048 */
bool _oecc53(void) { return false; }
uint32_t _oecc71(void) { return 0; }
uint32_t _oecc86(void) { return 0; }
const char *_oecc90(void) { return "LSI OEMCrypto v15.2, 64-bit port for the Exynos 9820"; }

OEMCryptoResult _oecc50(OEMCrypto_SESSION session, uint8_t *public_cert,
			size_t *public_cert_length)
{
	(void)session; (void)public_cert; (void)public_cert_length;
	return OEMCrypto_ERROR_NOT_IMPLEMENTED;
}

/*
 * Only used for OEM certificate provisioning; this device provisions with a
 * keybox. The stock library returns success without doing anything, which
 * would leave the caller with an empty key, so report it as unimplemented.
 */
OEMCryptoResult _oecc51(OEMCrypto_SESSION session, const uint32_t *unaligned_nonce,
			const uint8_t *encrypted_message_key, size_t encrypted_message_key_length,
			const uint8_t *enc_rsa_key, size_t enc_rsa_key_length,
			const uint8_t *enc_rsa_key_iv, uint8_t *wrapped_rsa_key,
			size_t *wrapped_rsa_key_length)
{
	(void)session; (void)unaligned_nonce; (void)encrypted_message_key;
	(void)encrypted_message_key_length; (void)enc_rsa_key; (void)enc_rsa_key_length;
	(void)enc_rsa_key_iv; (void)wrapped_rsa_key; (void)wrapped_rsa_key_length;
	return OEMCrypto_ERROR_NOT_IMPLEMENTED;
}

OEMCryptoResult _oecc54(uint16_t *version)
{
	(void)version;
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc55(const uint8_t *buffer, size_t buffer_length)
{
	(void)buffer; (void)buffer_length;
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc57(void) { return OEMCrypto_SUCCESS; }

OEMCryptoResult _oecc69(OEMCrypto_SESSION session, const uint8_t *pst, size_t pst_length)
{
	(void)session; (void)pst; (void)pst_length;
	return OEMCrypto_ERROR_NOT_IMPLEMENTED;
}

OEMCryptoResult _oecc70(uint64_t time_since_license_received, uint64_t time_since_first_decrypt,
			uint64_t time_since_last_decrypt, OEMCrypto_Usage_Entry_Status status,
			uint8_t *server_mac_key, uint8_t *client_mac_key, const uint8_t *pst,
			size_t pst_length)
{
	(void)time_since_license_received; (void)time_since_first_decrypt;
	(void)time_since_last_decrypt; (void)status; (void)server_mac_key;
	(void)client_mac_key; (void)pst; (void)pst_length;
	return OEMCrypto_ERROR_NOT_IMPLEMENTED;
}

OEMCryptoResult _oecc78(const uint8_t *buffer, size_t length)
{
	(void)buffer; (void)length;
	return OEMCrypto_ERROR_NOT_IMPLEMENTED;
}

uint32_t _oecc85(void)
{
	if (!wv.initialized) {
		ALOGE("ResourceRatingTier: not initialized");
		return 0;
	}
	return 3;
}

OEMCryptoResult _oecc36(OEMCrypto_SESSION session, const uint8_t *message,
			size_t message_length, uint8_t *signature, size_t *signature_length,
			RSA_Padding_Scheme padding_scheme)
{
	wv_tci_t m;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (!signature_length)
		return OEMCrypto_ERROR_INVALID_CONTEXT;
	if (*signature_length < 0x100) {
		*signature_length = 0x100;
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}
	if (!message || !message_length || !signature)
		return OEMCrypto_ERROR_INVALID_CONTEXT;
	if (padding_scheme & 0x2) {
		/* PKCS1 block 1 signs at most 83 bytes, and only this scheme. */
		if (message_length >= 0x54)
			return OEMCrypto_ERROR_SIGNATURE_FAILURE;
	} else if (padding_scheme != 0x1) {
		return OEMCrypto_ERROR_SIGNATURE_FAILURE;
	}

	{
		const wv_extra_t e1 = EXTRA(message, message_length);
		const wv_extra_t e2 = EXTRA(signature, *signature_length);

		pthread_mutex_lock(&wv.lock);
		msg_init(&m, 0x1040);
		msg_put32(&m, 0x8, session);
		msg_put32(&m, 0x38, padding_scheme);
		if (wv_tee_call(&m, &e1, &e2, NULL) != 0) {
			pthread_mutex_unlock(&wv.lock);
			return OEMCrypto_ERROR_UNKNOWN_FAILURE;
		}
		*signature_length = msg_get32(&m, 0x34);
		pthread_mutex_unlock(&wv.lock);
	}
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc37(size_t *max)
{
	wv_tci_t m;

	if (!wv.initialized || !max)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x1105);
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	*max = msg_get32(&m, 0x10);
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc38(size_t *count)
{
	wv_tci_t m;

	if (!wv.initialized || !count)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x1104);
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	*count = msg_get32(&m, 0x10);
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc41(OEMCrypto_SESSION session, const uint8_t *content_key_id,
			size_t content_key_id_length, uint8_t *key_control_block,
			size_t *key_control_block_length)
{
	wv_tci_t m;

	if (!wv.initialized || !key_control_block_length)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (*key_control_block_length < 0x10)
		return OEMCrypto_ERROR_SHORT_BUFFER;
	*key_control_block_length = 0x10;
	if (!content_key_id || !key_control_block || content_key_id_length > 0x10)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x1102);
	msg_put32(&m, 0x8, session);
	memcpy(msg_at(&m, 0xc), content_key_id, content_key_id_length);
	msg_put32(&m, 0x1c, (uint32_t)content_key_id_length);
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		uint32_t ta = m.ret;

		pthread_mutex_unlock(&wv.lock);
		return ta == OEMCrypto_ERROR_NO_CONTENT_KEY ? ta : OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	memcpy(key_control_block, msg_at(&m, 0x20), 0x10);
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc44(OEMCrypto_HDCP_Capability *current, OEMCrypto_HDCP_Capability *maximum)
{
	wv_tci_t m;

	if (!wv.initialized || !current || !maximum)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x10a0);
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	*maximum = (OEMCrypto_HDCP_Capability)*msg_at(&m, 0x10);
	*current = (OEMCrypto_HDCP_Capability)*msg_at(&m, 0x11);
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc45(void)
{
	wv_tci_t m;
	int ret;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x1101);
	ret = wv_tee_call(&m, NULL, NULL, NULL);
	pthread_mutex_unlock(&wv.lock);
	return ret == 0 ? OEMCrypto_SUCCESS : OEMCrypto_ERROR_UNKNOWN_FAILURE;
}

/* The trusted app answers with the patch level in the return code word. */
uint8_t _oecc46(void)
{
	wv_tci_t m;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x110b);
	wv_tee_call_raw(&m);
	pthread_mutex_unlock(&wv.lock);
	return (uint8_t)m.ret;
}

OEMCryptoResult _oecc88(OEMCrypto_SESSION session, uint32_t frame_number, const uint8_t *hash,
			size_t hash_length)
{
	const wv_extra_t e1 = EXTRA(hash, hash_length);
	wv_tci_t m;
	uint32_t ta;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x1107);
	msg_put32(&m, 0x8, session);
	msg_put32(&m, 0xc, frame_number);
	if (wv_tee_call(&m, &e1, NULL, NULL) == 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);
	if (ta == OEMCrypto_ERROR_SHORT_BUFFER || ta == OEMCrypto_ERROR_INVALID_SESSION)
		return ta;
	if (ta == OEMCrypto_ERROR_OUTPUT_TOO_LARGE)
		return OEMCrypto_ERROR_BUFFER_TOO_LARGE;
	return OEMCrypto_ERROR_DECRYPT_FAILED;
}

OEMCryptoResult _oecc89(OEMCrypto_SESSION session, uint32_t *failed_frame_number)
{
	const wv_extra_t e1 = EXTRA(failed_frame_number, sizeof(uint32_t));
	wv_tci_t m;
	uint32_t ta;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	pthread_mutex_lock(&wv.lock);
	msg_init(&m, 0x1108);
	msg_put32(&m, 0x8, session);
	if (wv_tee_call(&m, failed_frame_number ? &e1 : NULL, NULL, NULL) == 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	}
	ta = m.ret;
	pthread_mutex_unlock(&wv.lock);
	return ta == 0 ? OEMCrypto_ERROR_UNKNOWN_FAILURE : ta;
}
