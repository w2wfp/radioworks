# DMR Capacity Plus and Linked Capacity Plus (mobile station, receive)

A radio on a MOTOTRBO Capacity Plus site follows the site's rest channel rather than a
control channel, as a Tier III radio follows a TSCC (dmr-trunking.md). Capacity Plus is
Motorola's single-site pseudo-trunking: up to 8 repeaters, all idle radios on one Rest
Channel, every call starting there, and the rest channel moving to another repeater when
a call takes the one it was on. Linked Capacity Plus is the same site logic across
several sites, each with its own rest channel.

No public specification describes the protocol on the air. Everything in this document is
field layouts read from recordings of real systems, and it says so where a field's meaning
is an inference. The engine is `core/dmr/trunk/cp_ms.c`, its tests are
`tests/host/cpTest.c`.

## 1. The logical slot number

Capacity Plus numbers its traffic as *logical slot numbers* (LSN), 1 to 16. LSN 2n-1 is
timeslot 1 of repeater n and LSN 2n is timeslot 2 of it. The codeplug's repeater n has a
receive and a transmit frequency; both timeslots are carried on that frequency pair, so two
LSNs always map to one repeater (`cp_lsn_chan()`).

| LSN | Repeater | Timeslot |
|---|---|---|
| 1 | 1 | 1 |
| 2 | 1 | 2 |
| 3 | 2 | 1 |
| 4 | 2 | 2 |
| … | … | … |
| 15 | 8 | 1 |
| 16 | 8 | 2 |

## 2. Finding and keeping the rest channel

A rest channel beacons every two seconds, and any of three messages names it. All of them
carry the rest LSN in five bits and the site number in five bits (a single site sends 0).

| Message | Where | Fields |
|---|---|---|
| Rest channel announcement | short LC, SLCO 15, marker `0x10` | byte 0 `0x10`, byte 1 bits 7-5 flags and bits 4-0 rest LSN, byte 2 bits 7-3 site, bits 2-0 reserved |
| Preamble | CSBK, CSBKO `0x3D`, FID `0x10` | payload byte 0 bit 7 data, bit 6 group, byte 1 blocks to follow, bytes 2-4 target address, byte 5 bits 4-0 rest LSN, bytes 6-7 source address |
| Site status | CSBK, CSBKO `0x3E`, FID `0x10` | payload byte 0 bits 7-6 segment, bit 5 timeslot, bits 4-0 rest LSN, bytes 1-7 activity |

A radio that hears none of these for `CP_NOSIG_MS` (5 s, more than twice the beacon
period) hunts again: it samples each repeater of the pool for `CP_DWELL_MS` (700 ms) in
number order until one names a rest channel. A rest LSN outside the programmed pool is
counted in `unmapped` and is not tuned.

## 3. The site status and its activity stream

A site status can span up to 8 CSBK blocks; the segment field says where a block sits
(`0` a middle block, `1` the last, `2` the first, `3` the only one). The 7 activity octets of
each block are joined, then read as:

* a bank of 8 LSNs: one flag octet, then for each LSN whose flag bit is set one octet, the
  8-bit talkgroup of a group call;
* a second such bank for LSN 9-16;
* an options octet: bit 7 set means the private-call banks follow, the rest's meaning is
  unknown;
* optionally two banks of private calls, where each marked LSN then carries a 16-bit radio.

The engine keeps one assembler, not one per timeslot, so an interleaved multi-block status
on both timeslots drops the partial status rather than joining the two. A one-block status
(the common case) is unaffected.

## 4. Calls

A call starts on the rest channel. The Voice LC Header on it carries the grant, whose Full
LC names the rest channel that the radios *not* in the call move to, and the call keeps the
rest channel's LSN as its traffic channel.

| Grant | FLCO | FID | Fields (7 bytes of LC payload) |
|---|---|---|---|
| Group voice | `0x04` | `0x10` | byte 0 service options, bytes 1-2 reserved, byte 3 8-bit group address, byte 4 bits 4-0 rest LSN, bytes 5-6 source address |
| Private voice | `0x07` | `0x10` | byte 0 service options, bytes 1-3 24-bit target address, byte 4 bits 4-0 rest LSN, bytes 5-6 source address |

The group address is 8 bits on Capacity Plus, not the 24 bits of an ETSI group call. Late
entry uses the site status instead: a running group or private call on an LSN that names a
followed talkgroup (or this radio, for a private call) is followed from the activity
stream, which is what makes joining a call halfway through work.

A followed call ends after `CP_INACTIVE_MS` (5 s) with no burst on its slot, or
`CP_HANG_MS` (4 s) after a terminator with LC, or at `CP_CALL_MAX_MS` (5 min). The radio
then returns to the rest channel, or hunts when it does not know one. A call just left on
an LSN is not followed again for `CP_REGRANT_MS` (2 s).

## 5. The engine

`cp_ms.h` is the whole interface; it has no hardware dependency and its tests run on the
host with `make -p tests/host` and `tests/host/cpTest`.

| Call | Fed with |
|---|---|
| `cp_ms_start()` | the repeater pool, the talkgroups to follow, the radio's ID, options |
| `cp_ms_slc()` | every short LC the CACH carried, with its opcode |
| `cp_ms_csbk()` | every CSBK, with its slot and colour code |
| `cp_ms_grant()` | a Voice LC Header's Full LC (FLCO and FID) on the rest channel |
| `cp_ms_burst()` | each burst of the followed call, and its terminator |
| `cp_ms_lost()` | the receiver lost the signal |
| `cp_ms_poll()` | returns `CP_ACT_TUNE` with the repeater and slot to tune |

States are `CP_STATE_HUNT`, `CP_STATE_REST` and `CP_STATE_CALL`, as the Tier III engine's
(control becomes rest). Options: `CP_OPT_MONITOR` follows every talkgroup,
`CP_OPT_PRIVATE` follows private calls to `own_id`, `CP_OPT_LATE` joins running calls from
the site status, `CP_OPT_ANY_CC` ignores the programmed colour codes. A burst or CSBK on
another colour code is ignored, as on a conventional DMR channel.

## 6. The system record in the codeplug

A Capacity Plus or Linked Capacity Plus site is a system record of the generic layer, as a
Tier III one is (`dmr-trunking-codeplug.md`): key `CODEPLUG_KEY_SYSTEM + n - 1`, the same
header, and system type 5 (`CODEPLUG_SYSTYPE_DMR_CP`; Tier III stays 1, P25 keeps its
values). A build with `CONFIG_DMR_TRUNK` reads it through `core/dmr/trunk/cp_plug.c`
(`cp_plug_load()`), and host test `tests/host/cpPlugTest.c` covers it.

The header's transmit flag means what it means for Tier III: set, the radio would be a
subscriber of the site; clear, it follows the site and never transmits. Nothing in this
build transmits on a Capacity Plus site either way (8); the flag is kept so a record
written for a radio that can transmit is not silently changed.

The type's block, straight after the header:

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | Block version, 1. Any other value: the system is not usable |
| 1 | 1 | Options: 0x01 follow every talkgroup, 0x02 follow private calls to the radio's ID, 0x04 late entry from a site status, 0x08 ignore the programmed colour codes. Other bits are reserved (written 0, kept) |
| 2 | 1 | Repeaters in the pool, 0-8 (`CP_REP_MAX`) |
| 3 | 1 | Talkgroups to follow, 0-16 (`CP_TG_MAX`) |
| 4 | 9 each | A repeater: MS receive Hz (4), MS transmit Hz (4), colour code (1, 0xFF = any) |
| after the repeaters | 2 each | A talkgroup: its 8-bit group address (1), flags (1): bit 0 follow it when no channel asks for it, the rest reserved |

Repeater k in the record is the engine's `cp_rep_t[k - 1]`. A pool whose receive frequency
is 0 is not a repeater and ends the pool at that entry. The transmit frequency is the
repeater's other half of the pair; a record that does not know it writes 0, because a
receive-only follower never tunes to it. The colour code is per repeater, as a Tier III
control channel's is per channel; 0xFF, the default a RadioReference page gives, accepts
every colour code on that repeater.

The record holds no site or neighbour list: the radio learns the neighbours from the
neighbour report (CSBKO `0x3B`) it hears, and its coverage is the pool it was given.

**Talkgroups are 8 bits wide on this air interface.** The grant names the group address in
one octet (`CP_FLCO_GROUP_GRANT`, `lc[3]`), so a codeplug talkgroup whose address is above
255 cannot be followed at all: it is not truncated to its low octet, because truncating it
would follow a different group. The Codeplug Editor reports it as a problem instead. The
radio's own ID and a private call's 24-bit target are not affected.

## 7. The radio core

`radio_sm.c` runs the engine the way it runs the Tier III one, from the channel that is
selected:

| Event | What the core does |
|---|---|
| A channel of a Capacity Plus system is selected | `cp_plug_load()` reads the record, `cp_ms_start()` gets the pool, the record's talkgroups and options, the channel's group address and the radio's DMR ID |
| A short LC arrives | `cp_ms_slc()` with its opcode |
| A CSBK arrives | `cp_ms_csbk()` with the slot and colour code the burst carried |
| A Voice LC Header arrives on the rest channel | `cp_ms_grant()` with its FLCO and Full LC |
| A burst of the followed call arrives | `cp_ms_burst()`; the audio of a slot the engine follows plays as a conventional call's does |
| The receiver loses the signal | `cp_ms_lost()` |
| Every pass of the DMR work (10-30 ms) | `cp_ms_poll()`; `CP_ACT_TUNE` retunes the receiver to that repeater's receive frequency and listens to that timeslot, which is how the radio moves with the rest channel and into a call |
| Another channel or zone is selected, or the channel stops | `cp_ms_stop()` |

The channel's group address is the talkgroup the radio answers; the record's talkgroups are
the rest it follows, which is the RX group list of a Tier III channel by another name. The
monitor option follows every talkgroup on the site, as digital monitor does on a
conventional channel.

The colour-code filter is the engine's: a burst or CSBK on a colour code the repeater's
entry does not name is ignored, as on a conventional DMR channel. A Capacity Plus channel
is receive only: the radio does not register or affiliate, so the site does not know it is
there (8).

## 8. What is not here yet

* **Transmitting.** This is a follower, as the Tier III engine is for a radio without
  `CONFIG_DMR_TRUNK_TX`: no registration, no call requests, no access rules. A Capacity
  Plus site is never transmitted on, whatever the system record's transmit flag says.
* **Data revert windows** (CSBKO `0x29`, `0x2A`): parsed in the reference notes, not acted
  on. A data call's window is ignored.
* **Linked Capacity Plus roaming.** The neighbour report (CSBKO `0x3B`) is decoded and
  kept (`nb`, `nb_site`), but the engine does not move to a neighbour site.
* **Hytera XPT** is a different one again: the same CSBKO range is not enough to follow it,
  and nothing here reads it.
* **Connect Plus** is a different protocol (its own control channel and CSBKO values, FID
  `0x06`); nothing here follows it. The Codeplug Editor refuses a Connect Plus page for
  that reason rather than importing the site as a Capacity Plus one.

## Sources

* MOTOTRBO System Planner: the rest channel, call start and rest channel move (Capacity
  Plus Single Site, Multi Site).
* RadioReference's Capacity Plus threads: CSBKO 62 (`0x3E`) channel status and the
  neighbour report.
* The `dmrgo` reference implementation (USA-RedDragon), whose Capacity Plus follower and
  PDU definitions agree with the layouts above.
