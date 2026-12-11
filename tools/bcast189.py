#!/usr/bin/env python3
# W2WFP 1.8.9: a broadcast band whose second receiver doesn't answer plays on the channel receiver.
# Applies the change to a checkout by anchored replacement; fails loudly, changing nothing on a miss.
import io
import sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else "."


def read(p):
    with io.open(ROOT + "/" + p, encoding="utf-8") as f:
        return f.read()


def write(p, s):
    with io.open(ROOT + "/" + p, "w", encoding="utf-8") as f:
        f.write(s)


def sub(path, old, new, count=1):
    s = read(path)
    n = s.count(old)
    if n != count:
        sys.exit("bcast189: %s: %d matches for %r" % (path, n, old[:80]))
    write(path, s.replace(old, new))


# --- core/radio/radio_sm.h: the flag beside bcast_on ---
sub("core/radio/radio_sm.h",
    "\tbool bcast_on;\t\t\t// the broadcast receiver is powered (radio_bcast.h)\n",
    "\tbool bcast_on;\t\t\t// the broadcast receiver is powered (radio_bcast.h)\n"
    "\tbool bcast_missing;\t\t// it didn't answer: the band is heard on the channel receiver from then on (bcast_tune)\n")

# --- core/radio/radio_sm.c: the step in the band, whichever receiver plays it ---
sub("core/radio/radio_sm.c",
    "#if CONFIG_BCAST_FM\n\tif (sm->view.bcast)\n\t\thz = radio_bcast_step_hz(sm->set.bcast_step);\n#endif\n",
    "#if CONFIG_BCAST_FM\n"
    "\t// The band, whether the broadcast receiver plays it or the channel receiver does (bcast_tune): the stations are\n"
    "\t// 200 kHz apart where the odd tenths are, and that is the step the user set for it. Not in the air band, which\n"
    "\t// starts at the broadcast band's top (108 MHz) and keeps its own step\n"
    "\tif (radio_bcast_band(sm->view.ch.rx_hz) && !sm->view.am)\n"
    "\t\thz = radio_bcast_step_hz(sm->set.bcast_step);\n"
    "#endif\n")

# --- core/radio/radio_sm.c: bcast_tune, the fallback ---
sub("core/radio/radio_sm.c",
    "\tsm->view.bcast = !sm->view.am && !sm->hotspot && radio_bcast_channel(&sm->view.ch);\n"
    "\tif (!sm->view.bcast) {\n"
    "\t\tbcast_power(sm, false);\n"
    "\t\tsm->view.bcast_fault = false;\n"
    "\t\treturn;\n"
    "\t}\n"
    "\tbcast_power(sm, true);\n"
    "\tsm->view.bcast_fault = !sm->bcast_on || !board.bcast->tune(radio_bcast_khz(sm->view.ch.rx_hz));\n",
    "\tsm->view.bcast = !sm->view.am && !sm->hotspot && !sm->bcast_missing && radio_bcast_channel(&sm->view.ch);\n"
    "\tif (!sm->view.bcast) {\n"
    "\t\tbcast_power(sm, false);\n"
    "\t\t// A receiver that didn't answer keeps saying so while the band plays on the channel receiver\n"
    "\t\tsm->view.bcast_fault = sm->bcast_missing && radio_bcast_band(sm->view.ch.rx_hz);\n"
    "\t\treturn;\n"
    "\t}\n"
    "\tbcast_power(sm, true);\n"
    "\tif (!sm->bcast_on || !board.bcast->tune(radio_bcast_khz(sm->view.ch.rx_hz))) {\n"
    "\t\t// The receiver didn't answer (no chip on this board, or a dead one) or refused the frequency. The band is\n"
    "\t\t// received on the channel receiver from then on, which tune() tunes there once view.bcast is false: the\n"
    "\t\t// station is heard, not left silent because a second receiver didn't answer. bcast_fault keeps saying why\n"
    "\t\tsm->bcast_missing = true;\n"
    "\t\tsm->view.bcast = false;\n"
    "\t\tsm->view.bcast_fault = true;\n"
    "\t\tbcast_power(sm, false);\n"
    "\t\treturn;\n"
    "\t}\n"
    "\tsm->view.bcast_fault = false;\n")

# --- core/radio/radio_sm.c: tune() with the wide filter on the channel receiver ---
sub("core/radio/radio_sm.c",
    "\tif (!sm->view.am && !sm->view.bcast)\n"
    "\t\tboard.radio->rx(sm->view.ch.rx_hz, air ? RADIO_BW_12K5 : (radio_bw_t)sm->view.ch.bw,\n"
    "\t\t\t\tmode != RADIO_MODE_FM ? &no_tone : &sm->view.ch.rx_tone);\n",
    "\tradio_bw_t rx_bw = air ? RADIO_BW_12K5 : (radio_bw_t)sm->view.ch.bw;\n"
    "#if CONFIG_BCAST_FM\n"
    "\t// The band on the channel receiver (its broadcast receiver didn't answer): a station is wideband FM, so the\n"
    "\t// widest filter the chip has, not the channel's narrow one\n"
    "\tif (!sm->view.bcast && radio_bcast_band(sm->view.ch.rx_hz))\n"
    "\t\trx_bw = RADIO_BW_25K;\n"
    "#endif\n"
    "\tif (!sm->view.am && !sm->view.bcast)\n"
    "\t\tboard.radio->rx(sm->view.ch.rx_hz, rx_bw, mode != RADIO_MODE_FM ? &no_tone : &sm->view.ch.rx_tone);\n")

# --- tests/host/radioListenBandsTest.c: the dead receiver now falls back ---
TEST_OLD = """static void test_bcast_dead(void)
{
\tstart();
\tbc.dead = true;\t\t// the receiver doesn't answer: a fault, quiet, still no transmit
\treq(RREQ_ZONE_POS, 6);
\trun(100);
\tCHECK(sm.view.bcast && sm.view.bcast_fault && !bc.on && sm.view.state == RS_IDLE);
\tptt(true);
\tCHECK(sm.view.tx_deny == TXDENY_BCAST && hw.tx_calls == 0);
\tptt(false);
}
"""
TEST_NEW = """static void test_bcast_dead(void)
{
\tstart();
\tbc.dead = true;\t\t// the receiver doesn't answer: the band plays on the channel receiver instead of going silent
\tint rx = hw.rx_calls;
\treq(RREQ_ZONE_POS, 6);\t// WXYZ 101.100
\trun(100);
\tCHECK(!sm.view.bcast && sm.view.bcast_fault && !bc.on && !bc.audio);
\tCHECK(hw.rx_calls == rx + 1 && hw.rx_hz == 101100000);\t// the channel receiver, where it wasn't tried before
\tCHECK(sm.view.ch.mode == RADIO_MODE_FM);\t// still an FM, receive-only band
\t// Tried once, not on every tune: a receiver that didn't answer won't start answering
\tint pw = bc.power_calls;
\treq(RREQ_ZONE_POS, 7);\t// the DMR channel at 99.900: FM here too, on the channel receiver
\trun(100);
\tCHECK(bc.power_calls == pw && !bc.on);
\tCHECK(!sm.view.bcast && sm.view.bcast_fault && hw.rx_hz == 99900000 && sm.view.ch.mode == RADIO_MODE_FM);
\t// No transmit there, whatever plays it
\tptt(true);
\tCHECK(sm.view.tx_deny == TXDENY_BCAST && hw.tx_calls == 0);
\tptt(false);
\t// The VFO steps by the broadcast step in the band, playing on either receiver
\tCHECK(sm.view.vfo_step_hz == 200000);
\treq(RREQ_VFO_SET, 100100000);
\trun(50);
\tCHECK(!sm.view.bcast && hw.rx_hz == 100100000);
\treq(RREQ_VFO_STEP, 1);
\trun(30);
\tCHECK(sm.view.ch.rx_hz == 100300000 && sm.view.vfo_step_hz == 200000);
}
"""
sub("tests/host/radioListenBandsTest.c", TEST_OLD, TEST_NEW)

# --- docs/spec/airband-and-broadcast.md ---
sub("docs/spec/airband-and-broadcast.md",
    "on it. The helpers are in `core/radio/radio_bcast.h`. The channel receiver stays on its last frequency, muted.",
    "on it. The helpers are in `core/radio/radio_bcast.h`. The channel receiver stays on its last frequency, muted —\n"
    "unless the receiver doesn't answer, and the band is heard on the channel receiver instead (4.3).")
sub("docs/spec/airband-and-broadcast.md",
    "| Tuning | the receiver is powered and tuned to the nearest point of its grid (`radio_bcast_khz`). Leaving the range powers it off. If the chip doesn't answer, `view.bcast_fault` is set and the radio stays idle |",
    "| Tuning | the receiver is powered and tuned to the nearest point of its grid (`radio_bcast_khz`). Leaving the range powers it off. If the chip doesn't answer (no chip on the board, a dead one), or it refuses the frequency, `view.bcast_fault` is set and **the band plays on the channel receiver instead**: `view.bcast` is false, `radio_sm_t.bcast_missing` keeps the receiver from being tried again, and the tune goes to the channel receiver at that frequency with the widest FM filter the chip has. A broadcast channel is never left silent because a second receiver didn't answer; the fault still shows on the debug link |")

# --- docs/testing/dm32-bringup.md ---
sub("docs/testing/dm32-bringup.md",
    "| The VFO on 100.1 MHz, then a local station: `bcast=1`, `bcast_fault=0`, the signal meter moves; the knob steps 200 kHz on the odd tenths | the tuner glue, the squelch threshold |",
    "| The VFO on 100.1 MHz, then a local station: `bcast=1`, `bcast_fault=0`, the signal meter moves; the knob steps 200 kHz on the odd tenths | the tuner glue, the squelch threshold |\n"
    "| The same on a radio whose tuner doesn't answer: `bcast=0`, `bcast_fault=1`, the station heard on the channel receiver and the meter moving | the fallback to the channel receiver (`radio_sm.c`, `bcast_tune`): until a station is heard there, only this radio's chip can say whether 65-108 MHz reaches it at all |")

# --- docs/spec/hardware-dm32.md ---
sub("docs/spec/hardware-dm32.md",
    "| B1 | Is the RDA5807M really at PTA25 / PTA26, and does it answer at 0x11? | 11: chip ID 0x58xx over the debug link probe |",
    "| B1 | Is the RDA5807M really at PTA25 / PTA26, and does it answer at 0x11? | 11: chip ID 0x58xx over the debug link probe. One user's radio at 1.8.8: silent in 88-108 MHz on both a channel and the VFO, the signal meter dead, which is what a tuner that never answers looks like. The core now falls back to the channel receiver there (`bcast_tune`, `view.bcast_fault`), so the band is heard on the FD6818 if that chip reaches it (its band table's top row covers 74 MHz up) |")

# --- docs/user/07-channels-zones-vfo.md ---
sub("docs/user/07-channels-zones-vfo.md",
    "| The broadcast band (65 to 108 MHz on most receivers) | FM broadcast, on the radio's broadcast receiver. Home shows \"Broadcast FM\" |",
    "| The broadcast band (65 to 108 MHz on most receivers) | FM broadcast, on the radio's broadcast receiver. Home shows \"Broadcast FM\". On a radio whose broadcast receiver doesn't answer, the band plays on the main receiver instead: no \"Broadcast FM\" chip, and the station is heard (and the meter moves) as on any FM channel |")
sub("docs/user/07-channels-zones-vfo.md",
    "Either way you can type any frequency, 90.2 for example. In the air band **Auto** steps 25 kHz; set the VFO step to\n8.33 kHz for the narrow channels.",
    "Either way you can type any frequency, 90.2 for example. Those steps apply whether the station plays on the broadcast\nreceiver or on the main receiver. In the air band **Auto** steps 25 kHz; set the VFO step to 8.33 kHz for the narrow\nchannels.")

# --- docs/user/23-radios.md (the DM-32UV section) ---
sub("docs/user/23-radios.md",
    "  the radio yet. Broadcast covers 65 to 108 MHz.\n- No VOX yet: the board code that reads the microphone level isn't written.",
    "  the radio yet. Broadcast covers 65 to 108 MHz. The radio's own broadcast tuner (a second chip on PTB25 / PTB26)\n"
    "  has never answered: when it doesn't, the band is heard on the main receiver instead.\n"
    "- No VOX yet: the board code that reads the microphone level isn't written.")

print("bcast189: applied")
