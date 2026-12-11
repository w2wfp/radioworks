// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The DMR receive log (core/debuglink/debuglink_dmrlog.c, docs/spec/debuglink.md 3.31): start hooks the call stack,
// bursts land in the ring as 32-byte records, READ drains them in order, a full ring drops the newest and counts it,
// stop unhooks and frees.
#include <stdio.h>
#include <string.h>
#include "debuglink/debuglink.h"
#include "debuglink/debuglink_proto.h"
#include "dmr/call/dmr_call.h"

static int checks, fails;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

static dmr_rx_log_fn hooked;
void dmr_call_set_rx_log(dmr_rx_log_fn fn) { hooked = fn; }

static uint32_t get32(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24); }

static size_t cmd(uint8_t op, uint8_t *out)
{
	uint8_t req[1] = { op };
	return debuglink_cmd_dmrlog(req, 1, out, 1024);
}

int main(void)
{
	uint8_t out[1024];
	dmr_burst_t b;

	CHECK(cmd(DL_DMRLOG_STATUS, out) == 10 && out[0] == DL_ST_OK && out[1] == 0);
	CHECK(cmd(DL_DMRLOG_START, out) == 10 && out[1] == 1 && hooked != NULL);

	// A CSBK on slot 1, color code 9, its 12 octets; a data header on slot 2 with a bad CRC
	memset(&b, 0, sizeof b);
	b.kind = DMR_BURST_CSBK;
	b.ts = 1;
	b.cc = 9;
	b.sync = DMR_SYNC_BS;
	b.crc_ok = true;
	b.rssi_dbm = -87;
	b.len = 12;
	for (int i = 0; i < 12; i++)
		b.payload[i] = (uint8_t)(0xB0 + i);
	hooked(&b, 1234);
	b.kind = DMR_BURST_DATA_HEADER;
	b.ts = 2;
	b.crc_ok = false;
	hooked(&b, 1300);

	size_t n = cmd(DL_DMRLOG_READ, out);
	CHECK(n == 11 + 2 * 32 && out[10] == 2 && get32(out + 2) == 2 && get32(out + 6) == 0);
	const uint8_t *r = out + 11;
	CHECK(get32(r) == 1234 && r[4] == DMR_BURST_CSBK && r[5] == (1 << 4 | 9) && r[6] == DMR_SYNC_BS && r[7] == 1 &&
	      r[8] == 12 && (int8_t)r[9] == -87 && r[12] == 0xB0 && r[23] == 0xBB && r[24] == 0);
	r += 32;
	CHECK(get32(r) == 1300 && r[4] == DMR_BURST_DATA_HEADER && r[5] >> 4 == 2 && (r[7] & 1) == 0);
	CHECK(cmd(DL_DMRLOG_READ, out) == 11 && out[10] == 0);	// drained

	// A full ring: 64 kept, the rest dropped and counted; a reply takes only what fits
	for (int i = 0; i < 70; i++)
		hooked(&b, (uint32_t)(2000 + i));
	n = cmd(DL_DMRLOG_READ, out);
	CHECK(out[10] == 31 && n == 11 + 31 * 32 && get32(out + 6) == 6 && get32(out + 11) == 2000);
	n = cmd(DL_DMRLOG_READ, out);
	CHECK(out[10] == 31 && get32(out + 11) == 2031);
	n = cmd(DL_DMRLOG_READ, out);
	CHECK(out[10] == 2 && get32(out + 11 + 32) == 2063);

	// A long burst: the first 20 octets
	b.kind = DMR_BURST_RATE_1_DATA;
	b.len = 24;
	for (int i = 0; i < 24; i++)
		b.payload[i] = (uint8_t)i;
	hooked(&b, 5000);
	cmd(DL_DMRLOG_READ, out);
	CHECK(out[10] == 1 && out[11 + 8] == 24 && out[11 + 12 + 19] == 19);

	CHECK(cmd(DL_DMRLOG_STOP, out) == 10 && out[1] == 0 && hooked == NULL);
	uint8_t bad[1] = { 9 };
	CHECK(debuglink_cmd_dmrlog(bad, 1, out, 1024) == 1 && out[0] == DL_ST_BAD_ARG);
	printf("# dmrRxLogTest: %d checks, %s\n", checks, fails ? "FAILED" : "PASSED");
	return fails != 0;
}
