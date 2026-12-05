// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Host tests for the Capacity Plus follower (core/dmr/trunk/cp_ms.c, docs/spec/dmr-capacity-plus.md). The frames are
// built to the field layouts the spec records: LSN 1 and 2 are the timeslots of repeater 1, a site status carries the
// rest LSN and the activity stream, and a voice grant carries the 8-bit group address (or the 24-bit target) and the
// rest channel that the radios not in the call move to.
#include <stdio.h>
#include <string.h>

#include "dmr/trunk/cp_ms.h"

static int checks, failures;

static void check(bool ok, const char *what)
{
	checks++;
	if (!ok) {
		failures++;
		printf("FAIL %s\n", what);
	}
}

static void eq_int(long got, long want, const char *what)
{
	checks++;
	if (got != want) {
		failures++;
		printf("FAIL %s: got %ld want %ld\n", what, got, want);
	}
}

// A CSBK: the opcode in the low six bits of byte 0, the FID in byte 1, then the 64-bit payload
static void csbk(uint8_t d[12], uint8_t opcode, uint8_t fid, const uint8_t p[8])
{
	memset(d, 0, 12);
	d[0] = (uint8_t)(opcode & 0x3F);
	d[1] = fid;
	memcpy(&d[2], p, 8);
}

// A one-block site status with a single group call: LSN 4, talkgroup tg, rest channel rest
static void status_single(uint8_t d[12], uint8_t rest, uint8_t lsn, uint8_t tg)
{
	uint8_t p[8];

	memset(p, 0, sizeof p);
	p[0] = (uint8_t)((3 << 6) | (rest & 0x1F));	// segment SINGLE, timeslot 1
	if (lsn <= 8) {
		p[1] = (uint8_t)(0x80 >> (lsn - 1));	// the flag octet of LSN 1..8
		p[2] = tg;
	} else {
		p[1] = 0;
		p[2] = 0;
		p[3] = (uint8_t)(0x80 >> (lsn - 9));	// the flag octet of LSN 9..16
		p[4] = tg;
	}
	csbk(d, CP_CSBK_SITE_STATUS, CP_FID, p);
}

static cp_cfg_t cfg4(void)
{
	cp_cfg_t c;

	memset(&c, 0, sizeof c);
	c.nrep = 4;
	for (uint8_t i = 0; i < 4; i++) {
		c.rep[i].rx_hz = 461000000u + i * 12500u;
		c.rep[i].tx_hz = 466000000u + i * 12500u;
		c.rep[i].cc = CP_CC_ANY;
	}
	c.tg[0] = 41;
	c.ntg = 1;
	c.own_id = 0x3039;
	c.opts = CP_OPT_LATE | CP_OPT_PRIVATE;
	return c;
}

int main(void)
{
	uint8_t d[12], lc[7], p[3];
	cp_grant_t g;
	cp_act_t a;
	uint8_t rep, slot, rest, site;
	bool slot2;
	const uint8_t *act;

	// --- the field decoders
	check(cp_lsn_chan(1, &rep, &slot) && rep == 1 && slot == 1, "LSN 1 is repeater 1 timeslot 1");
	check(cp_lsn_chan(2, &rep, &slot) && rep == 1 && slot == 2, "LSN 2 is repeater 1 timeslot 2");
	check(cp_lsn_chan(6, &rep, &slot) && rep == 3 && slot == 2, "LSN 6 is repeater 3 timeslot 2");
	check(cp_lsn_chan(16, &rep, &slot) && rep == 8 && slot == 2, "LSN 16 is repeater 8 timeslot 2");
	check(!cp_lsn_chan(0, &rep, &slot), "LSN 0 has no repeater");
	check(!cp_lsn_chan(17, &rep, &slot), "LSN 17 has no repeater");

	p[0] = CP_FID;
	p[1] = 6;
	p[2] = (uint8_t)(2 << 3);	// Linked Capacity Plus site 2
	check(cp_slc_rest(CP_SLCO_REST, p, &rest, &site), "the rest channel short LC decodes");
	eq_int(rest, 6, "rest LSN from the short LC");
	eq_int(site, 2, "site number from the short LC");
	p[0] = 0x06;
	check(!cp_slc_rest(CP_SLCO_REST, p, &rest, &site), "another FID is not a rest channel");
	check(!cp_slc_rest(0x0A, p, &rest, &site), "another short LC opcode is not a rest channel");

	status_single(d, 5, 4, 41);
	check(cp_csbk_site_status(d, &rest, &p[0], &slot2, &act), "a site status decodes");
	eq_int(rest, 5, "rest LSN from the site status");
	check(!slot2, "timeslot 1 of the site status");
	eq_int(p[0], 3, "the status is a single block");

	{
		uint8_t q[8] = { 0x00, 0x00, 0x00, 0x00, 0, 0x0F, 0, 0 };

		csbk(d, CP_CSBK_PREAMBLE, CP_FID, q);
		check(cp_csbk_preamble(d, &rest), "a preamble decodes");
		eq_int(rest, 15, "rest LSN from the preamble");
	}
	{
		uint8_t q[8] = { 0x03, (uint8_t)((1 << 7) | (2 << 3) | 2), 0x41, 0x51, 0x61, 0x71, 0, 0 };
		uint8_t nb[CP_NEIGHBORS], count = 0;

		csbk(d, CP_CSBK_NEIGHBORS, CP_FID, q);
		check(cp_csbk_neighbors(d, &rest, &site, nb, &count), "a neighbour report decodes");
		eq_int(rest, 3, "rest LSN from the neighbour report");
		eq_int(site, 2, "site number from the neighbour report");
		eq_int(count, 2, "two neighbours");
		eq_int(nb[0], 0x41, "neighbour 1 is site 4, rest LSN 1");
	}

	memset(lc, 0, sizeof lc);
	lc[0] = 0x00;	// service options
	lc[3] = 41;	// group address
	lc[4] = 6;	// rest LSN
	lc[5] = 0x12;	// source address
	lc[6] = 0x34;
	check(cp_lc_grant(CP_FLCO_GROUP_GRANT, CP_FID, lc, &g, &rest), "a group voice grant decodes");
	eq_int((long)g.addr, 41, "the group address");
	eq_int(g.src, 0x1234, "the caller");
	eq_int(rest, 6, "rest LSN from the grant");
	check(!g.individual, "a group grant is not individual");

	memset(lc, 0, sizeof lc);
	lc[1] = 0x00;
	lc[2] = 0x30;
	lc[3] = 0x39;
	lc[4] = 3;
	lc[5] = 0x00;
	lc[6] = 0x07;
	check(cp_lc_grant(CP_FLCO_PRIVATE_GRANT, CP_FID, lc, &g, &rest), "a private voice grant decodes");
	eq_int((long)g.addr, 0x3039, "the target radio");
	eq_int(rest, 3, "rest LSN from the private grant");
	check(g.individual, "a private grant is individual");
	check(!cp_lc_grant(0x03, CP_FID, lc, &g, &rest), "another FLCO is not a grant");
	check(!cp_lc_grant(CP_FLCO_GROUP_GRANT, 0x06, lc, &g, &rest), "another FID is not a grant");

	// --- hunting, the rest channel and a late entry from the site status
	{
		cp_ms_t ms;
		cp_cfg_t c = cfg4();

		cp_ms_start(&ms, &c, 0);
		a = cp_ms_poll(&ms, 0);
		eq_int(a.kind, CP_ACT_TUNE, "hunting tunes the first repeater");
		eq_int(a.rep, 1, "hunting tunes repeater 1");
		eq_int(a.slot, 0, "hunting listens to both timeslots");

		a = cp_ms_poll(&ms, CP_DWELL_MS + 1);
		eq_int(a.rep, 2, "hunting moves on to repeater 2");

		p[0] = CP_FID;
		p[1] = 6;	// repeater 3
		p[2] = 0;
		cp_ms_slc(&ms, 1000, CP_SLCO_REST, p);
		a = cp_ms_poll(&ms, 1010);
		eq_int(a.kind, CP_ACT_TUNE, "the rest channel is tuned");
		eq_int(a.rep, 3, "repeater 3 carries rest LSN 6");
		eq_int(a.why, CP_WHY_REST, "the retune is for the rest channel");
		eq_int(a.state, CP_STATE_REST, "the radio is on the rest channel");

		status_single(d, 5, 4, 41);	// a group call on LSN 4 (repeater 2, timeslot 2), rest moves to 5
		cp_ms_csbk(&ms, 1100, 1, CP_CC_ANY, d);
		a = cp_ms_poll(&ms, 1110);
		eq_int(a.kind, CP_ACT_TUNE, "a call of interest is followed from the site status");
		eq_int(a.why, CP_WHY_CALL, "the retune is for the call");
		eq_int(a.rep, 2, "the call is on repeater 2");
		eq_int(a.slot, 2, "the call is on timeslot 2");
		eq_int(a.call.lsn, 4, "the call's LSN");
		eq_int((long)a.call.addr, 41, "the call's talkgroup");
		check(a.call.late, "the call was found late");
		eq_int(a.state, CP_STATE_CALL, "the radio follows the call");
		eq_int(ms.grants, 1, "one call followed");

		cp_ms_burst(&ms, 1200, 2, CP_CC_ANY, false);
		cp_ms_burst(&ms, 1300, 1, CP_CC_ANY, false);	// the other timeslot is ignored
		a = cp_ms_poll(&ms, 1400);
		eq_int(a.kind, CP_ACT_NONE, "the call carries on");

		cp_ms_burst(&ms, 1500, 2, CP_CC_ANY, true);	// terminator with LC
		a = cp_ms_poll(&ms, 1500 + CP_HANG_MS - 10);
		eq_int(a.kind, CP_ACT_NONE, "the hang time holds the slot");
		a = cp_ms_poll(&ms, 1500 + CP_HANG_MS + 10);
		eq_int(a.kind, CP_ACT_TUNE, "after the hang time the rest channel is tuned");
		eq_int(a.why, CP_WHY_REST, "the retune is for the rest channel");
		eq_int(a.rep, 3, "rest LSN 5 is repeater 3");
		eq_int(a.state, CP_STATE_REST, "the radio is back on the rest channel");

		a = cp_ms_poll(&ms, 1500 + CP_HANG_MS + 10 + CP_NOSIG_MS + 1);
		eq_int(a.kind, CP_ACT_NONE, "a silent rest channel starts the hunt");
		a = cp_ms_poll(&ms, 1500 + CP_HANG_MS + 20 + CP_NOSIG_MS);
		eq_int(a.kind, CP_ACT_TUNE, "hunting tunes again");
		eq_int(a.why, CP_WHY_HUNT, "the retune is a hunt");
		eq_int(a.rep, 1, "the hunt starts at repeater 1");
	}

	// --- a talkgroup that is not ours is not followed
	{
		cp_ms_t ms;
		cp_cfg_t c = cfg4();

		cp_ms_start(&ms, &c, 0);
		p[0] = CP_FID;
		p[1] = 6;
		p[2] = 0;
		cp_ms_slc(&ms, 10, CP_SLCO_REST, p);
		(void)cp_ms_poll(&ms, 20);
		status_single(d, 5, 4, 99);
		cp_ms_csbk(&ms, 30, 1, CP_CC_ANY, d);
		a = cp_ms_poll(&ms, 40);
		eq_int(a.state, CP_STATE_REST, "another talkgroup's call is not followed");

		ms.cfg.opts |= CP_OPT_MONITOR;
		status_single(d, 5, 4, 99);
		cp_ms_csbk(&ms, 60, 1, CP_CC_ANY, d);
		a = cp_ms_poll(&ms, 70);
		eq_int(a.state, CP_STATE_CALL, "monitor follows every talkgroup");
		eq_int((long)a.call.addr, 99, "monitor follows the talkgroup heard");
	}

	// --- a grant on the rest channel, a private call and the colour code
	{
		cp_ms_t ms;
		cp_cfg_t c = cfg4();

		c.rep[2].cc = 3;	// repeater 3 (rest LSN 5 and 6) runs colour code 3
		cp_ms_start(&ms, &c, 0);
		p[0] = CP_FID;
		p[1] = 6;
		p[2] = 0;
		cp_ms_slc(&ms, 10, CP_SLCO_REST, p);
		a = cp_ms_poll(&ms, 20);
		eq_int(a.rep, 3, "the rest channel is repeater 3");

		memset(lc, 0, sizeof lc);
		lc[3] = 41;
		lc[4] = 8;	// everyone else moves to LSN 8
		lc[5] = 0x01;
		lc[6] = 0x02;
		cp_ms_grant(&ms, 30, 1, 4, CP_FLCO_GROUP_GRANT, CP_FID, lc);
		a = cp_ms_poll(&ms, 40);
		eq_int(a.kind, CP_ACT_NONE, "a grant on another colour code is ignored");

		cp_ms_grant(&ms, 50, 1, 3, CP_FLCO_GROUP_GRANT, CP_FID, lc);
		a = cp_ms_poll(&ms, 60);
		eq_int(a.state, CP_STATE_CALL, "a grant of our talkgroup is followed");
		eq_int(a.rep, 3, "the call is on the rest channel's repeater");
		eq_int(a.slot, 2, "the call holds the rest channel's timeslot (LSN 6)");
		eq_int((long)a.call.addr, 41, "the call's talkgroup");
		eq_int(a.call.src, 0x0102, "the caller");
		check(!a.call.late, "a call from a grant is not late");
		eq_int(a.rest_lsn, 8, "the rest channel moved to LSN 8");

		cp_ms_burst(&ms, 70, 2, 3, false);
		a = cp_ms_poll(&ms, 80);
		eq_int(a.state, CP_STATE_CALL, "the grant's call carries on");

		cp_ms_burst(&ms, 81, 2, 4, false);	// the wrong colour code
		a = cp_ms_poll(&ms, 7000);
		eq_int(a.state, CP_STATE_REST, "a call with no burst on our colour code is left");
		eq_int(a.rep, 4, "the rest channel LSN 8 is repeater 4");

		// a private call to this radio
		memset(lc, 0, sizeof lc);
		lc[1] = 0x00;
		lc[2] = 0x30;
		lc[3] = 0x39;
		lc[4] = 7;
		lc[5] = 0x00;
		lc[6] = 0x07;
		cp_ms_grant(&ms, 7100, 1, CP_CC_ANY, CP_FLCO_PRIVATE_GRANT, CP_FID, lc);
		a = cp_ms_poll(&ms, 7200);
		eq_int(a.state, CP_STATE_CALL, "a private call to us is followed");
		check(a.call.individual, "the private call is individual");
		eq_int((long)a.call.addr, 0x3039, "the private call's target");
	}

	// --- the signal is lost
	{
		cp_ms_t ms;
		cp_cfg_t c = cfg4();

		cp_ms_start(&ms, &c, 0);
		p[0] = CP_FID;
		p[1] = 1;
		p[2] = 0;
		cp_ms_slc(&ms, 10, CP_SLCO_REST, p);
		(void)cp_ms_poll(&ms, 20);
		eq_int(ms.state, CP_STATE_REST, "on the rest channel before the loss");
		cp_ms_lost(&ms, 30);
		a = cp_ms_poll(&ms, 31);
		eq_int(a.state, CP_STATE_HUNT, "a lost signal starts the hunt");
		eq_int(a.why, CP_WHY_HUNT, "the retune is a hunt");
		eq_int(a.rep, 1, "the hunt starts at repeater 1");
	}

	// --- a rest channel that is not in the pool is not followed
	{
		cp_ms_t ms;
		cp_cfg_t c = cfg4();

		cp_ms_start(&ms, &c, 0);
		(void)cp_ms_poll(&ms, 0);
		p[0] = CP_FID;
		p[1] = 12;	// repeater 6, past the four in the pool
		p[2] = 0;
		cp_ms_slc(&ms, 10, CP_SLCO_REST, p);
		a = cp_ms_poll(&ms, 20);
		eq_int(a.kind, CP_ACT_NONE, "an unmapped rest channel is not tuned");
		eq_int(ms.unmapped, 1, "the unmapped rest channel is counted");
	}

	printf("# cpTest: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
