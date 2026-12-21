// SPDX-License-Identifier: Apache-2.0
/*
 * DecryptCENC and CopyBuffer.
 *
 * Every subsample becomes a 0x50 byte record in a per-session 0xa10 byte
 * DECRYPT_CENC message (count at +0x8, records from +0x10, at most 32). The
 * records of a sample are collected until the last subsample, then the
 * session's staged input is copied into the physically contiguous input
 * buffer and the whole batch goes to the trusted app in one call. A sample
 * that is first and last subsample at once uses the shared slot 64.
 *
 * Record layout (32-bit words unless noted):
 *   0x00 session        0x04 output type    0x08 u8 is_encrypted
 *   0x09 iv[16]         0x1c block_offset   0x20 length
 *   0x28 u64 input phys 0x30 length         0x38 u64 output phys
 *   0x40 pattern encrypt, skip, offset      0x4c u8 subsample flags
 */
#define LOG_TAG "wv_oemcrypto"

#include <log/log.h>

#include "oemcrypto_internal.h"

#define REC_SIZE	0x50
#define REC_MAX		32

/* Secure output buffers are native handles with the dma-buf fd first. */
struct wv_native_handle {
	int version;
	int num_fds;
	int num_ints;
	int data[];
};

struct decrypt_req {
	uint32_t session;
	uint32_t out_type;
	uint8_t is_encrypted;
	const uint8_t *iv;
	uint32_t block_offset;
	const uint8_t *data;
	uint32_t length;
	uint8_t *clear_out;	/* clear output */
	uint64_t secure_phys;	/* secure output, offset included */
	uint32_t secure_offset;
	uint8_t subsample_flags;
	uint32_t max_length;
	uint32_t pattern[3];
};

static wv_tci_t slots[WV_MAX_SESSIONS + 1];

static int build_record(uint8_t *rec, const struct decrypt_req *r, unsigned int slot)
{
	uint8_t *staging = wv.staging[slot];
	uint64_t in_phys, out_phys = 0;
	uint32_t v;

	if (!wv.cin.va || !wv.cin.phys) {
		ALOGE("DecryptCENC: no crypto buffer");
		return -1;
	}
	if (r->length > WV_STAGING_SIZE || !staging) {
		ALOGE("DecryptCENC: %u bytes do not fit the staging buffer", r->length);
		return -1;
	}

	memset(rec, 0, REC_SIZE);
	memcpy(rec + 0x00, &r->session, 4);
	memcpy(rec + 0x04, &r->out_type, 4);
	rec[0x08] = r->is_encrypted;
	memcpy(rec + 0x09, r->iv, 0x10);
	memcpy(rec + 0x1c, &r->block_offset, 4);
	rec[0x4c] = r->subsample_flags;
	memcpy(rec + 0x40, r->pattern, sizeof(r->pattern));

	if (r->out_type == OEMCrypto_BufferType_Secure) {
		if (r->secure_offset > WV_STAGING_SIZE - r->length) {
			ALOGE("DecryptCENC: secure offset %u out of range", r->secure_offset);
			return -1;
		}
		memcpy(staging + r->secure_offset, r->data, r->length);
		in_phys = wv.cin.phys + r->secure_offset;
		out_phys = r->secure_phys;
	} else {
		memcpy(staging, r->data, r->length);
		in_phys = wv.cin.phys;
		if (r->out_type == OEMCrypto_BufferType_Clear)
			out_phys = wv.cout.phys;
	}

	v = r->length;
	memcpy(rec + 0x20, &v, 4);
	memcpy(rec + 0x28, &in_phys, 8);
	memcpy(rec + 0x30, &v, 4);
	if (r->out_type != OEMCrypto_BufferType_Direct)
		memcpy(rec + 0x38, &out_phys, 8);
	return 0;
}

static OEMCryptoResult decrypt_result(uint32_t ta)
{
	switch (ta) {
	case OEMCrypto_ERROR_INVALID_CONTEXT:
		return ta;
	case 0x2b:
		return OEMCrypto_ERROR_KEY_EXPIRED;
	case 0x2c:
		return OEMCrypto_ERROR_INSUFFICIENT_HDCP;
	default:
		return OEMCrypto_ERROR_DECRYPT_FAILED;
	}
}

/* Copy the staged input in, send the slot's batch, and hand back clear output. */
static OEMCryptoResult send_batch(unsigned int slot, const struct decrypt_req *r)
{
	wv_tci_t *s = &slots[slot];
	wv_tci_t m;

	memcpy(wv.cin.va, wv.staging[slot], r->max_length);
	s->cmd = WV_CMD_DECRYPT_CENC;
	if (msg_get32(s, 0x8) > REC_MAX) {
		ALOGE("DecryptCENC: too many subsamples in one sample");
		msg_put32(s, 0x8, 0);
		return (OEMCryptoResult)-1;
	}

	memcpy(&m, s, sizeof(m));
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		msg_put32(s, 0x8, 0);
		return decrypt_result(m.ret);
	}
	if (r->out_type == OEMCrypto_BufferType_Clear)
		memcpy(r->clear_out, wv.cout.va, r->length);
	msg_put32(s, 0x8, 0);
	return OEMCrypto_SUCCESS;
}

static OEMCryptoResult add_record(unsigned int slot, const struct decrypt_req *r, int reset)
{
	wv_tci_t *s = &slots[slot];
	uint32_t count;

	if (reset) {
		memset(s, 0, sizeof(*s));
		s->cmd = WV_CMD_DECRYPT_CENC;
	}
	count = msg_get32(s, 0x8);
	if (count >= REC_MAX) {
		ALOGE("DecryptCENC: more than %d subsamples", REC_MAX);
		return (OEMCryptoResult)-1;
	}
	wv.cur_slot = slot;
	if (build_record(msg_at(s, 0x10 + count * REC_SIZE), r, slot) < 0)
		return (OEMCryptoResult)-1;
	msg_put32(s, 0x8, count + 1);
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc48(OEMCrypto_SESSION session, const uint8_t *data_addr, size_t data_length,
			bool is_encrypted, const uint8_t *iv, size_t block_offset,
			OEMCrypto_DestBufferDesc *out_buffer,
			const OEMCrypto_CENCEncryptPatternDesc *pattern, uint8_t subsample_flags)
{
	struct decrypt_req r;
	OEMCryptoResult res;
	int slot;

	if (!wv.initialized) {
		ALOGE("DecryptCENC: not initialized");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	if (!iv || !data_addr || !data_length || !out_buffer || !pattern)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	memset(&r, 0, sizeof(r));
	r.session = session;
	r.out_type = out_buffer->type;
	r.is_encrypted = is_encrypted;
	r.iv = iv;
	r.block_offset = (uint32_t)block_offset;
	r.data = data_addr;
	r.length = (uint32_t)data_length;
	r.subsample_flags = subsample_flags;
	r.pattern[0] = (uint32_t)pattern->encrypt;
	r.pattern[1] = (uint32_t)pattern->skip;
	r.pattern[2] = (uint32_t)pattern->offset;

	pthread_mutex_lock(&wv.lock);

	switch (out_buffer->type) {
	case OEMCrypto_BufferType_Clear:
		if (!out_buffer->buffer.clear.address) {
			pthread_mutex_unlock(&wv.lock);
			return OEMCrypto_ERROR_INVALID_CONTEXT;
		}
		if (!is_encrypted) {
			if (out_buffer->buffer.clear.max_length < data_length) {
				pthread_mutex_unlock(&wv.lock);
				return OEMCrypto_ERROR_SHORT_BUFFER;
			}
			memcpy(out_buffer->buffer.clear.address, data_addr, data_length);
			pthread_mutex_unlock(&wv.lock);
			return OEMCrypto_SUCCESS;
		}
		r.clear_out = out_buffer->buffer.clear.address;
		r.max_length = out_buffer->buffer.clear.max_length > WV_CBUF_SIZE ?
			       WV_CBUF_SIZE + 1 : (uint32_t)out_buffer->buffer.clear.max_length;
		break;
	case OEMCrypto_BufferType_Secure: {
		const struct wv_native_handle *h = out_buffer->buffer.secure.handle;
		uint64_t phys;

		if (!h || h->num_fds < 1) {
			pthread_mutex_unlock(&wv.lock);
			return OEMCrypto_ERROR_INVALID_CONTEXT;
		}
		if (wv_secmem_fd2phys(wv.smem_fd, h->data[0], &phys) < 0) {
			pthread_mutex_unlock(&wv.lock);
			ALOGE("DecryptCENC: no physical address for the secure buffer");
			return OEMCrypto_ERROR_DECRYPT_FAILED;
		}
		r.secure_offset = (uint32_t)out_buffer->buffer.secure.offset;
		r.secure_phys = phys + out_buffer->buffer.secure.offset;
		r.max_length = out_buffer->buffer.secure.max_length > WV_CBUF_SIZE ?
			       WV_CBUF_SIZE + 1 : (uint32_t)out_buffer->buffer.secure.max_length;
		break;
	}
	default:	/* direct */
		r.max_length = 0;
		break;
	}

	if (data_length > WV_CBUF_SIZE || r.max_length > WV_CBUF_SIZE) {
		pthread_mutex_unlock(&wv.lock);
		ALOGE("DecryptCENC: %zu bytes is more than the crypto buffer", data_length);
		return OEMCrypto_ERROR_OUTPUT_TOO_LARGE;
	}
	if (r.max_length < data_length && r.out_type != OEMCrypto_BufferType_Direct) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}

	if ((subsample_flags & 3) == (OEMCrypto_FirstSubsample | OEMCrypto_LastSubsample)) {
		res = add_record(WV_SHARED_SLOT, &r, 1);
		if (res == OEMCrypto_SUCCESS)
			res = send_batch(WV_SHARED_SLOT, &r);
		pthread_mutex_unlock(&wv.lock);
		return res;
	}

	slot = wv_slist_find(session);
	if (slot < 0) {
		pthread_mutex_unlock(&wv.lock);
		ALOGE("DecryptCENC: unknown session %u", session);
		return OEMCrypto_ERROR_INVALID_SESSION;
	}

	switch (subsample_flags & 3) {
	case OEMCrypto_FirstSubsample:
		res = add_record(slot, &r, 1);
		break;
	case OEMCrypto_LastSubsample:
		res = add_record(slot, &r, 0);
		if (res == OEMCrypto_SUCCESS)
			res = send_batch(slot, &r);
		break;
	default:
		res = add_record(slot, &r, 0);
		break;
	}
	pthread_mutex_unlock(&wv.lock);
	return res;
}

OEMCryptoResult _oecc93(OEMCrypto_SESSION session, const uint8_t *data_addr, size_t data_length,
			OEMCrypto_DestBufferDesc *out_buffer, uint8_t subsample_flags)
{
	const struct wv_native_handle *h;
	uint64_t phys, out_phys;
	size_t max;
	wv_tci_t m;

	(void)session;
	(void)subsample_flags;

	if (!wv.initialized) {
		ALOGE("CopyBuffer: not initialized");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	if (!data_addr || !data_length || !out_buffer)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	pthread_mutex_lock(&wv.lock);
	switch (out_buffer->type) {
	case OEMCrypto_BufferType_Direct:
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	case OEMCrypto_BufferType_Clear:
		if (!out_buffer->buffer.clear.address) {
			pthread_mutex_unlock(&wv.lock);
			return OEMCrypto_ERROR_INVALID_CONTEXT;
		}
		if (out_buffer->buffer.clear.max_length < data_length) {
			pthread_mutex_unlock(&wv.lock);
			return OEMCrypto_ERROR_SHORT_BUFFER;
		}
		memcpy(out_buffer->buffer.clear.address, data_addr, data_length);
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_SUCCESS;
	case OEMCrypto_BufferType_Secure:
		break;
	default:
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_INVALID_CONTEXT;
	}

	h = out_buffer->buffer.secure.handle;
	if (!h || h->num_fds < 1) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_INVALID_CONTEXT;
	}
	max = out_buffer->buffer.secure.max_length;
	if (max < data_length) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}
	if (wv_secmem_fd2phys(wv.smem_fd, h->data[0], &phys) < 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_DECRYPT_FAILED;
	}
	if (data_length > WV_CBUF_SIZE || max > WV_CBUF_SIZE) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_OUTPUT_TOO_LARGE;
	}
	if (!wv.cin.va || !wv.cin.phys) {
		pthread_mutex_unlock(&wv.lock);
		ALOGE("CopyBuffer: no crypto buffer");
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	out_phys = phys + out_buffer->buffer.secure.offset;

	memcpy(wv.cin.va, data_addr, data_length);
	msg_init(&m, WV_CMD_COPY_BUFFER);
	msg_put32(&m, 0x8, (uint32_t)phys);	/* left over from fd2phys in the stock library */
	msg_put32(&m, 0xc, (uint32_t)data_length);
	msg_put64(&m, 0x10, wv.cin.phys);
	msg_put32(&m, 0x18, (uint32_t)data_length);
	msg_put64(&m, 0x20, out_phys);
	if (wv_tee_call(&m, NULL, NULL, NULL) != 0) {
		pthread_mutex_unlock(&wv.lock);
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}
	pthread_mutex_unlock(&wv.lock);
	return OEMCrypto_SUCCESS;
}
