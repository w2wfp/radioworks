// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Run the board's mode switch with a beep completion injected immediately after the RF table writes register 0x47.
#include <assert.h>
#include <stdio.h>
#include "platform.h"
#include "dm32.h"

static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t s) { (void)s; }
static uint32_t dac;
#define hrc_irq_save irq_save
#define hrc_irq_restore irq_restore
#undef DAC_DATA_B
#define DAC_DATA_B dac
#include "../../dm32/radio_dm32.c"

static const band_t test_bands[] = { { 136000000u, 174000000u, true }, { 400000000u, 480000000u, true },
	{ 108000000u, 137000000u, false } };
const board_t board = { .name = "DM-36 test", .bands = test_bands, .band_count = 3, .radio = &dm32_radio };
static uint16_t af, adc;
static bool am_on;
static uint32_t regs[C7_RF_MODE / 4u + 1u];
static bool end_beep, amplifier;

void fd6818_set_mode(fd6818_t *dev, fd6818_mode_t next)
{
	uint16_t table_af = next == FD6818_MODE_DMR ? 0x6943 : 0x6042;
	af = table_af;
	if (end_beep) {
		assert(pcm_on);
		speaker_pcm(false);
		assert(af == table_af);
	}
}

void fd6818_af_mute(fd6818_t *dev, bool mute) { af = mute ? 0x6042 : 0x6142; }
void fd6818_write(fd6818_t *dev, uint8_t reg, uint16_t val)
{
	if (rf_b && reg == FD_REG_RX_GATE) {
		assert(val == FD_RX_GATE_OPEN || val == FD_RX_GATE_CLOSED);
		return;
	}
	assert(reg == 0x48 || (rf_b && (reg == FD_REG_CSS_A || reg == FD_REG_CSS_B)));
}
void fd6818_rx_sleep(fd6818_t *dev, bool sleep, fd6818_mode_t m) {}
void hrc7000_fm_idle(hrc7000_t *d) {}
void hrc7000_dmr_enter(hrc7000_t *d, uint32_t bias, uint8_t gain) {}
void hrc7000_audio_bits(hrc7000_t *d, uint32_t set, uint32_t clear) {}
void hrc_audio_pcm_ring(hrc7000_t *d, bool on) {}
void hrc7000_codec_dac_to_tx(hrc7000_t *d, bool on) {}
void fd6818_set_freq(fd6818_t *d, uint32_t hz) {}
void fd6818_set_bandwidth(fd6818_t *d, uint16_t bw) {}
void fd6818_set_state(fd6818_t *d, uint16_t st) {}
void fd6818_set_rx_tone(fd6818_t *d, fd6818_tone_t type, uint16_t hz) {}
void fd6818_set_am(fd6818_t *d, bool on) { d->am = on; am_on = on; }
void hrc7000_fm_rx(hrc7000_t *d, bool wide) {}
void hrc7000_fm_tx(hrc7000_t *d, bool wide) {}
void fd6818_fm_tx_prepare(fd6818_t *d) {}
void fd6818_tx_audio(fd6818_t *d, bool on) {}
uint16_t bf_cal_power_level(uint32_t hz, uint8_t level) { (void)level; return hz < 200000000u ? 4000u : 3000u; }
void hrc_pin_write(uint8_t pin, bool level) { if (pin == PIN_AMP_EN) amplifier = level; }
void hrc_dac_b_power(bool on) {}
void hrc_dmr_enter(void) {}
void hrc_dmr_leave(void) {}
void hrc_rfburst_disarm(void) {}
bool hrc_rfburst_armed(void) { return false; }
uint8_t bf_cal_tx_center(void) { return 128; }
uint16_t bf_cal_modcal(uint32_t hz) { return 0; }

void hrc_adc_init(void) {}
void hrc_pin_in(uint8_t pin) {}
void hrc_pin_out(uint8_t pin, bool on) {}
uint32_t hal_millis(void) { return 0; }
uint16_t hrc_adc_read(uint8_t ch) { assert(ch == KNOB_ADC_CH); return adc; }

static void test_mode_change(void)
{
	modem.regs = regs;
	regs[C7_RF_MODE / 4u] = HRC7000_RF_MODE_DEFAULT;
	fd.bus = &fd_bus.bus;
	rx_audio = true;
	set_mode(RADIO_MODE_DMR);
	assert((regs[C7_RF_MODE / 4u] & C7_RF_MODE_AF_GAIN) == C7_AF_GAIN_A);
	set_mode(RADIO_MODE_FM);
	assert(regs[C7_RF_MODE / 4u] == HRC7000_RF_MODE_DEFAULT);
	rf_b = true;	// the newer section keeps its start-up gain
	speaker_pcm(true);
	assert(af == 0x6042);
	end_beep = true;
	set_mode(RADIO_MODE_DMR);
	end_beep = false;
	assert(!pcm_on && af == 0x6943);
	assert(regs[C7_RF_MODE / 4u] == HRC7000_RF_MODE_DEFAULT);
	speaker_pcm(true);
	speaker_pcm(false);
	assert(af == 0x6943);
	speaker_pcm(true);
	end_beep = true;
	set_mode(RADIO_MODE_FM);
	end_beep = false;
	assert(!pcm_on && af == 0x6042);
	speaker_pcm(true);
	speaker_pcm(false);
	assert(af == 0x6142);
}

static void test_aprs_receive_mute(void)
{
	for (unsigned muted = 0; muted < 2; muted++) {
		vol_muted = muted;
		audio(true);
		assert(amplifier == !muted);
		aprs_listen_route(true);
		assert(amplifier == !muted && af == 0x6142);
		aprs_listen_route(false);
		assert(amplifier == !muted && af == 0x6142);
	}
	audio(false);
	aprs_listen_route(true);
	assert(!amplifier && af == 0x6142);
	aprs_listen_route(false);
	assert(!amplifier && af == 0x6042);
}

static void test_volume_knob(void)
{
	// Endpoints, calibration knots, interpolation on both slopes, and saturation above the last knot.
	static const struct { uint16_t raw; int percent; } points[] = {
		{ 0, 0 }, { 29, 12 }, { 43, 18 }, { 57, 25 }, { 86, 37 }, { 114, 50 }, { 178, 56 },
		{ 243, 62 }, { 387, 75 }, { 459, 81 }, { 532, 87 }, { 671, 99 }, { 672, 100 }, { 1023, 100 },
	};
	for (unsigned i = 0; i < sizeof(points) / sizeof(points[0]); i++) {
		adc = points[i].raw;
		assert(board_power.volume() == points[i].percent);
	}
	int previous = 0;
	for (adc = 0; adc <= 1023; adc++) {
		int now = board_power.volume();
		assert(now >= previous && now <= previous + 1 && now <= 100);
		previous = now;
	}
}

static void test_vhf_drive_cap(void)
{
	// The DM-36 VHF row is capped at the shared fallback drive; UHF is left on its row (hardware-dm36.md 8.3).
	assert(drive_at(145500000u, 0) == 1408u);
	assert(drive_at(145500000u, 2) == 1408u);
	assert(drive_at(145500000u, 4) == 1408u);
	assert(drive_at(446000000u, 2) == 3000u);
	assert(board.radio->tx_drive_level(145500000u, 2) == 1408u);
	assert(board.radio->tx_drive_level(446000000u, 2) == 3000u);
}

static void test_am_on_setup_b(void)
{
	// The DM-36's B2F8 set-up has an AM table: AM is accepted. The DM-32's set-up B has none: still refused.
	modem.regs = regs;
	mode = RADIO_MODE_FM;
	rf_b = true;
	fd.variant = &fd6818_variant_b_dmr_b2f8;
	assert(rx_am(118100000u, RADIO_BW_25K) && am_on && have_rx);
	fd.variant = &fd6818_variant_b_dmr6943;
	have_rx = false;
	am_on = false;
	assert(!rx_am(118100000u, RADIO_BW_25K) && !am_on && !have_rx);
}

int main(void)
{
	test_mode_change();
	test_vhf_drive_cap();
	test_am_on_setup_b();
	test_aprs_receive_mute();
	test_volume_knob();
	puts("receiveControlTest: mode change, APRS receive mute, volume knob, VHF drive cap and AM on set-up B passed");
	return 0;
}
