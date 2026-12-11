// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// HR_C7000 broadcast FM receiver wiring (hrc_bcast.h; docs/spec/airband-and-broadcast.md 4)
#include "config.h"

#if CONFIG_BCAST_FM	// the whole file
#include "hrc_bcast.h"
#include "platform.h"
#include "hal_time.h"
#include "bcast/rda5807m/rda5807m_hal.h"

static const hrc_bcast_cfg_t *wiring;

static void scl(bool high)
{
	hrc_pin_out(wiring->scl_pin, high);
}

// Open drain: released (an input) or driven low
static void sda(bool high)
{
	if (high) {
		hrc_pin_in(wiring->sda_pin);
	} else {
		hrc_pin_out(wiring->sda_pin, false);
	}
}

static bool sda_in(void)
{
	return hrc_pin_read(wiring->sda_pin);
}

static const i2c_gpio_t bus = {
	.scl = scl, .sda = sda, .sda_in = sda_in, .delay_us = hal_delay_us, .half_us = 5,	// 100 kHz
};

static void enable(bool on)
{
	if (wiring->enable_pin != HRC_BCAST_NO_PIN) {
		hrc_pin_write(wiring->enable_pin, on ? wiring->enable_level : !wiring->enable_level);
	}
}

static void audio_path(bool on)
{
	if (wiring->audio_path != NULL) {
		wiring->audio_path(on);
	}
}

static const rda5807m_hal_cfg_t hal_cfg = {
	.bus = &bus,
	.delay_ms = hal_delay_ms,
	.enable = enable,
	.audio_path = audio_path,
	// 32.768 kHz crystal clocking, 75 us de-emphasis (the Americas), the datasheet's seek threshold
	.cfg = { .clk_mode = 0, .rclk_direct = false, .de_50us = false, .seek_th = 8 },
	.start_khz = 100000,
};

// --- The bench probe: its own pins, so it never disturbs a configured tuner's ---
static uint8_t p_sda, p_scl;

static void p_scl_set(bool high) { hrc_pin_out(p_scl, high); }
static void p_sda_set(bool high)
{
	if (high) {
		hrc_pin_in(p_sda);
	} else {
		hrc_pin_out(p_sda, false);
	}
}
static bool p_sda_in(void) { return hrc_pin_read(p_sda); }

static const i2c_gpio_t probe_bus = {
	.scl = p_scl_set, .sda = p_sda_set, .sda_in = p_sda_in, .delay_us = hal_delay_us, .half_us = 5,
};

void hrc_bcast_release(uint8_t sda_pin, uint8_t scl_pin)
{
	hrc_pin_in(sda_pin);
	hrc_pin_in(scl_pin);
}

uint8_t hrc_bcast_probe(uint8_t sda_pin, uint8_t scl_pin, uint16_t *id)
{
	p_sda = sda_pin;
	p_scl = scl_pin;
	*id = 0;
	hrc_pin_in(sda_pin);
	hrc_pin_out(scl_pin, true);
	hal_delay_us(20);
	uint8_t r;
	if (!hrc_pin_read(sda_pin)) {
		i2c_gpio_recover(&probe_bus);	// a slave left mid-byte lets go after nine clocks
		hal_delay_us(20);
	}
	if (!hrc_pin_read(sda_pin)) {
		r = HRC_BCAST_PROBE_SDA_LOW;
	} else {
		uint8_t reg = RDA5807M_REG_CHIPID, v[2] = { 0, 0 };
		if (i2c_gpio_write_read(&probe_bus, RDA5807M_I2C_ADDR, &reg, 1, v, sizeof v)) {
			*id = (uint16_t)((uint16_t)v[0] << 8 | v[1]);
			r = v[0] == RDA5807M_CHIP_ID ? HRC_BCAST_PROBE_FOUND : HRC_BCAST_PROBE_OTHER;
		} else {
			uint8_t none = 0;
			// The sequential address: a write of no bytes is the address alone (the tuner's state is not changed)
			r = i2c_gpio_write(&probe_bus, RDA5807M_I2C_ADDR - 1u, &none, 0) ? HRC_BCAST_PROBE_SEQ_ONLY :
				HRC_BCAST_PROBE_NO_ACK;
		}
	}
	hrc_bcast_release(sda_pin, scl_pin);
	return r;
}

void hrc_bcast_init(const hrc_bcast_cfg_t *cfg)
{
	wiring = cfg;
	hrc_pin_out(cfg->scl_pin, true);
	hrc_pin_in(cfg->sda_pin);
	if (cfg->enable_pin != HRC_BCAST_NO_PIN) {
		hrc_pin_out(cfg->enable_pin, !cfg->enable_level);
	}
	rda5807m_hal_init(&hal_cfg);
}

#endif	// CONFIG_BCAST_FM
