// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// HR_C7000 boards' broadcast FM receiver: an RDA5807-class tuner on two GPIO pins, bit-banged I2C (drivers/bus/i2c_gpio)
// and the shared chip HAL (drivers/bcast/rda5807m). The board gives its pins, the tuner's enable line if it has one
// and its audio path; board.bcast is then &rda5807m_hal. One tuner per radio.
#ifndef HRC_BCAST_H
#define HRC_BCAST_H

#include <stdint.h>
#include <stdbool.h>

#define HRC_BCAST_NO_PIN	0xFFu

typedef struct {
	uint8_t sda_pin, scl_pin;	// the I2C pins; SDA is driven open drain (the bus pull-up takes it high)
	uint8_t enable_pin;		// the tuner's enable line, HRC_BCAST_NO_PIN = none
	bool enable_level;		// the level on enable_pin that runs the tuner
	void (*audio_path)(bool on);	// the tuner's audio to the speaker (its amplifier, a source switch); may be NULL
} hrc_bcast_cfg_t;

// Pins idle, the tuner held off, the HAL set up. cfg must stay valid. Before the core starts, or from a bench check
void hrc_bcast_init(const hrc_bcast_cfg_t *cfg);

// A bench check (diagnostics): is an RDA5807-class tuner on these two pins? Read only: a recovery clock train, then the
// chip ID register at the random-access address (and an address check at the sequential one). Nothing is powered up and
// both pins are inputs again afterwards. Takes about 1 ms
enum {
	HRC_BCAST_PROBE_FOUND,		// the ID's high byte is the RDA5807M's (id holds the register)
	HRC_BCAST_PROBE_OTHER,		// something acknowledged at the address but the ID is another (id holds it)
	HRC_BCAST_PROBE_SEQ_ONLY,	// only the sequential address (0x10) acknowledged
	HRC_BCAST_PROBE_SDA_LOW,	// SDA low with the bus idle: no pull-up, or something else drives the pin
	HRC_BCAST_PROBE_NO_ACK,		// nothing acknowledged
};
uint8_t hrc_bcast_probe(uint8_t sda_pin, uint8_t scl_pin, uint16_t *id);
// Both pins back to inputs (the bench check's end; the tuner left as it is)
void hrc_bcast_release(uint8_t sda_pin, uint8_t scl_pin);

#endif
