// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// W2WFP FM radio (docs/spec/w2wfp.md 47): the presets and the last station, in the codeplug's settings area. The radio
// writes them and the CPS leaves them alone (kv.js areaForWrite keeps the radio's keys the editor didn't change)
#include "config.h"
#if CONFIG_BCAST_FM
#include "ui_svc.h"
#include "codeplug/codeplug_kv.h"

#define FMR_UNIT_HZ	10000u	// stored in 10 kHz units: 108 MHz is 10800, a u16

uint8_t ui_svc_fmr_presets(uint32_t *hz, uint8_t max)
{
	uint8_t b[UI_FMR_PRESETS_MAX * 2u];
	int len = codeplug_kv_get(CODEPLUG_KEY_W2_FMR_PRESETS, b, sizeof b);
	uint8_t n = 0;
	for (int i = 0; len > 0 && i + 1 < len && i + 1 < (int)sizeof b && n < max; i += 2) {
		uint32_t u = (uint32_t)b[i] | (uint32_t)b[i + 1] << 8;
		if (u != 0)
			hz[n++] = u * FMR_UNIT_HZ;
	}
	return n;
}

bool ui_svc_fmr_presets_set(const uint32_t *hz, uint8_t n)
{
	uint8_t b[UI_FMR_PRESETS_MAX * 2u];
	if (n > UI_FMR_PRESETS_MAX)
		return false;
	if (n == 0)
		return codeplug_kv_remove(CODEPLUG_KEY_W2_FMR_PRESETS);
	for (uint8_t i = 0; i < n; i++) {
		uint32_t u = hz[i] / FMR_UNIT_HZ;
		b[2u * i] = (uint8_t)u;
		b[2u * i + 1u] = (uint8_t)(u >> 8);
	}
	return codeplug_kv_set(CODEPLUG_KEY_W2_FMR_PRESETS, b, (uint16_t)(2u * n));
}

uint32_t ui_svc_fmr_last(void)
{
	uint8_t b[2];
	return codeplug_kv_get(CODEPLUG_KEY_W2_FMR_LAST, b, sizeof b) == 2 ? ((uint32_t)b[0] | (uint32_t)b[1] << 8) * FMR_UNIT_HZ : 0;
}

void ui_svc_fmr_last_set(uint32_t hz)
{
	uint32_t u = hz / FMR_UNIT_HZ;
	uint8_t b[2] = { (uint8_t)u, (uint8_t)(u >> 8) };
	(void)codeplug_kv_set(CODEPLUG_KEY_W2_FMR_LAST, b, sizeof b);
}
#endif
