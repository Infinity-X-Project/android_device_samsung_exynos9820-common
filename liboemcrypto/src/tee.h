/* SPDX-License-Identifier: Apache-2.0 */
/*
 * Transport to the TEEGRIS Widevine trusted app (WVDRM, OEMCrypto v15).
 *
 * Every command is one fixed 0xa10 byte message in shared memory: word 0
 * holds the command id (the reply sets bit 31), word 1 the trusted app's
 * return code (0 on success). Up to three caller buffers travel as extra
 * registered memory references.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#define WV_TCI_SIZE 0xa10

#define WV_EXTRA_IN  0x01
#define WV_EXTRA_OUT 0x10

typedef struct {
	uint32_t cmd;
	uint32_t ret;
	uint8_t payload[WV_TCI_SIZE - 8];
} wv_tci_t;

typedef struct {
	void *buf;
	size_t len;
	uint32_t flags; /* WV_EXTRA_IN and/or WV_EXTRA_OUT */
} wv_extra_t;

int wv_tee_open(void);
void wv_tee_close(void);
int wv_tee_connected(void);
/* 0 when the trusted app answered the command with return code 0, else -1. */
int wv_tee_call(wv_tci_t *msg, const wv_extra_t *e1, const wv_extra_t *e2,
		const wv_extra_t *e3);
/* Same, for commands that return a value in the return code word. */
int wv_tee_call_raw(wv_tci_t *msg);
