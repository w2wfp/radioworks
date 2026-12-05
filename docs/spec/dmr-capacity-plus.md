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

## 6. What is not here yet

* **The codeplug and the radio core.** The engine is written and tested, but no system
  record stores a Capacity Plus pool yet (`dmr-trunking-codeplug.md` covers Tier III), and
  `radio_sm.c` does not start it. That is the next stage: a `cap` system type with its
  repeater table, 8-bit talkgroups, and the same tune/slot handover the Tier III engine
  gets.
* **Transmitting.** This is a follower, as the Tier III engine is for a radio without
  `CONFIG_DMR_TRUNK_TX`: no registration, no call requests, no access rules.
* **Data revert windows** (CSBKO `0x29`, `0x2A`): parsed in the reference notes, not acted
  on. A data call's window is ignored.
* **Linked Capacity Plus roaming.** The neighbour report (CSBKO `0x3B`) is decoded and
  kept (`nb`, `nb_site`), but the engine does not move to a neighbour site.
* **Connect Plus** is a different protocol (its own control channel and CSBKO values, FID
  `0x06`); nothing here follows it.

## Sources

* MOTOTRBO System Planner: the rest channel, call start and rest channel move (Capacity
  Plus Single Site, Multi Site).
* RadioReference's Capacity Plus threads: CSBKO 62 (`0x3E`) channel status and the
  neighbour report.
* The `dmrgo` reference implementation (USA-RedDragon), whose Capacity Plus follower and
  PDU definitions agree with the layouts above.
