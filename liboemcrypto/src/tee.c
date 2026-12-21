// SPDX-License-Identifier: Apache-2.0
#define LOG_TAG "wv_oemcrypto"

#include <log/log.h>
#include <pthread.h>
#include <string.h>

#include "tee.h"
#include "tee_client_api.h"

/* 00000000-0000-0000-0000-00575644524d, "WVDRM" */
static const TEEC_UUID wv_ta_uuid = {
	0x00000000, 0x0000, 0x0000,
	{ 0x00, 0x00, 0x00, 0x57, 0x56, 0x44, 0x52, 0x4d },
};

static pthread_mutex_t tee_lock = PTHREAD_MUTEX_INITIALIZER;
static TEEC_Context tee_ctx;
static TEEC_Session tee_session;
static TEEC_SharedMemory tee_tci;
static TEEC_SharedMemory tee_extra[3];
static int tee_up;

int wv_tee_open(void)
{
	TEEC_Result res;

	if (tee_up)
		return 0;

	memset(&tee_ctx, 0, sizeof(tee_ctx));
	memset(&tee_session, 0, sizeof(tee_session));
	memset(&tee_tci, 0, sizeof(tee_tci));

	res = TEEC_InitializeContext(NULL, &tee_ctx);
	if (res != TEEC_SUCCESS) {
		ALOGE("TEEC_InitializeContext failed: %#x", res);
		return -1;
	}

	res = TEEC_OpenSession(&tee_ctx, &tee_session, &wv_ta_uuid,
			       TEEC_LOGIN_USER, NULL, NULL, NULL);
	if (res != TEEC_SUCCESS) {
		ALOGE("TEEC_OpenSession failed: %#x", res);
		TEEC_FinalizeContext(&tee_ctx);
		return -1;
	}

	tee_tci.size = WV_TCI_SIZE;
	tee_tci.flags = TEEC_MEM_INPUT | TEEC_MEM_OUTPUT;
	res = TEEC_AllocateSharedMemory(&tee_ctx, &tee_tci);
	if (res != TEEC_SUCCESS) {
		ALOGE("TEEC_AllocateSharedMemory failed: %#x", res);
		TEEC_CloseSession(&tee_session);
		TEEC_FinalizeContext(&tee_ctx);
		return -1;
	}

	tee_up = 1;
	return 0;
}

void wv_tee_close(void)
{
	if (!tee_up)
		return;
	TEEC_ReleaseSharedMemory(&tee_tci);
	TEEC_CloseSession(&tee_session);
	TEEC_FinalizeContext(&tee_ctx);
	tee_up = 0;
}

int wv_tee_connected(void)
{
	return tee_up;
}

/*
 * Parameter 0 is always the message. Extra buffer N goes in parameter N:
 * input only as a partial input reference, input and output as a partial
 * in/out reference. The stock library registers an output-only buffer but
 * leaves its parameter type at NONE, so the trusted app never sees it; that
 * is kept as is (no caller uses it).
 */
static int tee_call(wv_tci_t *msg, const wv_extra_t *e1, const wv_extra_t *e2,
		    const wv_extra_t *e3, int check_ret)
{
	const wv_extra_t *extra[3] = { e1, e2, e3 };
	int registered[3] = { 0, 0, 0 };
	TEEC_Operation op;
	uint32_t types = TEEC_MEMREF_PARTIAL_INOUT;
	uint32_t cmd;
	TEEC_Result res;
	int ret = 0;
	int i;

	if (!msg) {
		ALOGE("wv_tee_call: no message");
		return -1;
	}
	if (!tee_up) {
		ALOGE("wv_tee_call: trusted app session is not open");
		return -1;
	}

	cmd = msg->cmd;
	memset(&op, 0, sizeof(op));

	pthread_mutex_lock(&tee_lock);
	memcpy(tee_tci.buffer, msg, WV_TCI_SIZE);
	op.params[0].memref.parent = &tee_tci;
	op.params[0].memref.size = tee_tci.size;
	op.params[0].memref.offset = 0;

	for (i = 0; i < 3; i++) {
		const wv_extra_t *e = extra[i];
		uint32_t memflags, type = 0;

		if (!e || !e->buf)
			continue;

		if (e->flags & WV_EXTRA_IN) {
			if (e->flags & WV_EXTRA_OUT) {
				memflags = TEEC_MEM_INPUT | TEEC_MEM_OUTPUT;
				type = TEEC_MEMREF_PARTIAL_INOUT;
			} else {
				memflags = TEEC_MEM_INPUT;
				type = TEEC_MEMREF_PARTIAL_INPUT;
			}
		} else if (e->flags & WV_EXTRA_OUT) {
			memflags = TEEC_MEM_OUTPUT;
		} else {
			ALOGE("wv_tee_call: extra buffer %d has no direction", i + 1);
			ret = -1;
			goto out;
		}

		memset(&tee_extra[i], 0, sizeof(tee_extra[i]));
		tee_extra[i].buffer = e->buf;
		tee_extra[i].size = e->len;
		tee_extra[i].flags = memflags;
		res = TEEC_RegisterSharedMemory(&tee_ctx, &tee_extra[i]);
		if (res != TEEC_SUCCESS) {
			ALOGE("TEEC_RegisterSharedMemory(%d) failed: %#x", i + 1, res);
			ret = -1;
			goto out;
		}
		registered[i] = 1;
		types |= type << (4 * (i + 1));
		op.params[i + 1].memref.parent = &tee_extra[i];
		op.params[i + 1].memref.size = e->len;
		op.params[i + 1].memref.offset = 0;
	}

	op.paramTypes = types;
	res = TEEC_InvokeCommand(&tee_session, cmd, &op, NULL);
	if (res != TEEC_SUCCESS) {
		ALOGE("TEEC_InvokeCommand(%#x) failed: %#x", cmd, res);
		ret = -1;
	}

	memcpy(msg, tee_tci.buffer, WV_TCI_SIZE);
	if (msg->cmd != (cmd | 0x80000000u)) {
		ALOGE("trusted app answered %#x to command %#x", msg->cmd, cmd);
		ret = -1;
	}
	if (check_ret && msg->ret != 0) {
		ALOGE("trusted app returned %u for command %#x", msg->ret, cmd);
		ret = -1;
	}

out:
	for (i = 0; i < 3; i++)
		if (registered[i])
			TEEC_ReleaseSharedMemory(&tee_extra[i]);
	pthread_mutex_unlock(&tee_lock);
	return ret;
}

int wv_tee_call(wv_tci_t *msg, const wv_extra_t *e1, const wv_extra_t *e2,
		const wv_extra_t *e3)
{
	return tee_call(msg, e1, e2, e3, 1);
}

int wv_tee_call_raw(wv_tci_t *msg)
{
	return tee_call(msg, NULL, NULL, NULL, 0);
}
