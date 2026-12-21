// SPDX-License-Identifier: Apache-2.0
/*
 * Pre-v13 usage table calls. The trusted app hands back the whole table
 * (0x4000 bytes) and a generation number, which the library keeps under
 * /data/vendor/mediadrm/IDM<uid>/L1/ like the stock library does.
 */
#define LOG_TAG "wv_oemcrypto"

#include <errno.h>
#include <log/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "oemcrypto_internal.h"

#define USAGE_TABLE_SIZE 0x4000

static void usage_path(char *buf, size_t len, const char *file)
{
	snprintf(buf, len, "/data/vendor/mediadrm/IDM%u/L1/%s", (unsigned int)getuid(), file);
}

/* The stock library also writes the (32-bit) buffer address; keep the low half. */
static uint32_t addr32(const void *p)
{
	return (uint32_t)(uintptr_t)p;
}

/*
 * Run one table-returning command and store the table and the generation
 * number found at gen_off. No table file means nothing to keep: success.
 */
static OEMCryptoResult usage_store(wv_tci_t *m, const wv_extra_t *e1, const wv_extra_t *e2,
				   const wv_extra_t *e3, uint8_t *table, size_t gen_off)
{
	char tpath[256], gpath[256];
	OEMCryptoResult res = OEMCrypto_ERROR_UNKNOWN_FAILURE;
	FILE *tf, *gf;
	uint32_t gen;

	usage_path(tpath, sizeof(tpath), "UsageTable.dat");
	usage_path(gpath, sizeof(gpath), "GenerationNumber.dat");

	tf = fopen(tpath, "wbe");
	if (!tf) {
		ALOGE("open %s failed: %s", tpath, strerror(errno));
		return OEMCrypto_SUCCESS;
	}
	gf = fopen(gpath, "wbe");
	if (!gf) {
		ALOGE("open %s failed: %s", gpath, strerror(errno));
		fclose(tf);
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	}

	pthread_mutex_lock(&wv.lock);
	if (wv_tee_call(m, e1, e2, e3) == 0) {
		gen = msg_get32(m, gen_off);
		if (fwrite(table, 1, USAGE_TABLE_SIZE, tf) == USAGE_TABLE_SIZE &&
		    fwrite(&gen, 1, sizeof(gen), gf) == sizeof(gen))
			res = OEMCrypto_SUCCESS;
	}
	pthread_mutex_unlock(&wv.lock);

	fclose(gf);
	fclose(tf);
	return res;
}

OEMCryptoResult _oecc30(void)
{
	OEMCryptoResult res;
	uint8_t *table;
	wv_tci_t m;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;

	table = calloc(USAGE_TABLE_SIZE, 1);
	if (!table)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	{
		const wv_extra_t e1 = { table, USAGE_TABLE_SIZE, WV_EXTRA_IN | WV_EXTRA_OUT };

		msg_init(&m, 0x10b0);
		msg_put32(&m, 0x8, addr32(table));
		msg_put32(&m, 0xc, USAGE_TABLE_SIZE);
		res = usage_store(&m, &e1, NULL, NULL, table, 0x10);
	}
	free(table);
	return res;
}

OEMCryptoResult _oecc33(OEMCrypto_SESSION session, const uint8_t *pst, size_t pst_length,
			const uint8_t *message, size_t message_length,
			const uint8_t *signature, size_t signature_length)
{
	OEMCryptoResult res;
	uint8_t *table;
	wv_tci_t m;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (!pst || !pst_length || !message || !message_length || !signature ||
	    !signature_length || signature_length > 0x20)
		return OEMCrypto_ERROR_INVALID_CONTEXT;
	if (pst < message || pst_length > message_length ||
	    (size_t)(pst - message) > message_length - pst_length)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	table = calloc(USAGE_TABLE_SIZE, 1);
	if (!table)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	{
		const wv_extra_t e1 = { table, USAGE_TABLE_SIZE, WV_EXTRA_IN };
		const wv_extra_t e2 = { (void *)pst, pst_length, WV_EXTRA_IN };
		const wv_extra_t e3 = { (void *)message, message_length, WV_EXTRA_IN };

		msg_init(&m, 0x10e0);
		msg_put32(&m, 0x8, session);
		msg_put32(&m, 0xc, addr32(pst));
		msg_put32(&m, 0x10, (uint32_t)pst_length);
		msg_put32(&m, 0x14, addr32(message));
		msg_put32(&m, 0x18, (uint32_t)message_length);
		memcpy(msg_at(&m, 0x1c), signature, signature_length);
		msg_put32(&m, 0x3c, (uint32_t)signature_length);
		msg_put32(&m, 0x40, addr32(table));
		msg_put32(&m, 0x44, USAGE_TABLE_SIZE);
		res = usage_store(&m, &e1, &e2, &e3, table, 0x48);
	}
	free(table);
	return res;
}

OEMCryptoResult _oecc43(const uint8_t *pst, size_t pst_length)
{
	OEMCryptoResult res;
	uint8_t *table;
	wv_tci_t m;

	if (!wv.initialized)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	if (!pst || !pst_length)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	table = calloc(USAGE_TABLE_SIZE, 1);
	if (!table)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	{
		const wv_extra_t e1 = { table, USAGE_TABLE_SIZE, WV_EXTRA_IN };
		const wv_extra_t e2 = { (void *)pst, pst_length, WV_EXTRA_IN };

		msg_init(&m, 0x1106);
		msg_put32(&m, 0xc, addr32(pst));
		msg_put32(&m, 0x10, (uint32_t)pst_length);
		msg_put32(&m, 0x14, addr32(table));
		msg_put32(&m, 0x18, USAGE_TABLE_SIZE);
		res = usage_store(&m, &e1, &e2, NULL, table, 0x1c);
	}
	free(table);
	return res;
}

OEMCryptoResult _oecc34(void)
{
	char path[256];
	int i;
	static const char *const files[] = { "UsageTable.dat", "GenerationNumber.dat" };

	for (i = 0; i < 2; i++) {
		usage_path(path, sizeof(path), files[i]);
		if (access(path, F_OK) != 0) {
			ALOGE("%s does not exist", path);
			continue;
		}
		if (remove(path) != 0) {
			ALOGE("remove %s failed: %s", path, strerror(errno));
			return OEMCrypto_ERROR_UNKNOWN_FAILURE;
		}
	}
	return OEMCrypto_SUCCESS;
}

OEMCryptoResult _oecc32(OEMCrypto_SESSION session, const uint8_t *pst, size_t pst_length,
			uint8_t *buffer, size_t *buffer_length)
{
	wv_tci_t m;
	size_t need;

	if (!wv.initialized || !buffer_length)
		return OEMCrypto_ERROR_UNKNOWN_FAILURE;
	need = pst_length + 0x30;
	if (*buffer_length < need) {
		*buffer_length = need;
		return OEMCrypto_ERROR_SHORT_BUFFER;
	}
	if (!pst_length || !pst || !buffer)
		return OEMCrypto_ERROR_INVALID_CONTEXT;

	{
		const wv_extra_t e1 = { (void *)pst, pst_length, WV_EXTRA_IN };
		const wv_extra_t e2 = { buffer, need, WV_EXTRA_IN | WV_EXTRA_OUT };

		pthread_mutex_lock(&wv.lock);
		msg_init(&m, 0x2011);
		msg_put32(&m, 0x8, session);
		msg_put32(&m, 0x10, (uint32_t)pst_length);
		msg_put32(&m, 0x18, (uint32_t)*buffer_length);
		if (wv_tee_call(&m, &e1, &e2, NULL) != 0) {
			uint32_t ta = m.ret;

			pthread_mutex_unlock(&wv.lock);
			if (ta == 0x33)
				return OEMCrypto_ERROR_ENTRY_NEEDS_UPDATE;
			if (ta == 0x2e)
				return OEMCrypto_ERROR_WRONG_PST;
			return OEMCrypto_ERROR_UNKNOWN_FAILURE;
		}
		*buffer_length = msg_get32(&m, 0x18);
		pthread_mutex_unlock(&wv.lock);
	}
	return OEMCrypto_SUCCESS;
}
