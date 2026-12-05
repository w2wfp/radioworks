<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# 7. Scanning

[Guide home](README.md) · Back: [NXDN](06-nxdn.md) · Next: [Screens and keys](08-screens-and-keys.md)

RadioWorks scans the way commercial radios do: a zone scan, or a named **scan list** with **priority channels**.

## Start and stop

| Start | Stop |
|---|---|
| **OK**, **6** (Tools), **1** (Scan) | **Back** on Home |
| A side key set to **Scan** (Settings > Keys, or the Radio tab's Buttons) | The same key again |

A pop-up says what it scans: **"Scanning Fire List"** (a scan list) or **"Scanning Zone 3"** (the zone).

## Zone scan

With no scan list, the radio scans the zone's own channels in order. FM, DMR, P25 and NXDN channels can be mixed in one
zone.

- To leave a channel out of every scan, turn off its **Scan Add** in the Zone tab.
- During a scan, **#** then **1** skips the channel until the scan stops (a "nuisance delete").

## Scan lists

A scan list is a named list of up to 80 channels from **any zone**. You make lists on the **Scan** tab and pick which
list each zone scans.

| Setting | What it does |
|---|---|
| **Channels** | The channels to scan, in order |
| **Priority 1 / Priority 2** | Channels the radio checks often, even while scanning others. **None**, a channel, or **Selected** (the channel you were on when the scan started) |
| **Revert channel** | Where PTT talks during a scan: **Selected** (where you started), **Last called** (the last channel that stopped the scan), **Priority** (priority 1), or **Selected + Talkback** (the channel that stopped the scan for a call, else where you started) |
| **Dwell** | How long each channel is listened to |
| **Dropout delay** | How long the scan waits after a signal ends before moving on |
| **Look-back time** | How often the priority channels are checked while scanning. 2 seconds if you leave it blank |
| **Look-back while holding** | How often they are checked while you are listening to a call. **Never** (the default) so a call isn't cut |

The status line shows the list's name, and a **P** when the radio is on a priority channel.

> **Every channel in a scan list must also be in a zone.** The radio finds a channel through its zone. A channel that
> is in no zone is skipped (older firmware stopped the scan). The CPS's **Problems** tab warns you.

### Example: a fire scan list

You want to scan county fire, two mutual aid channels, and your club repeater, with county fire as priority.

1. **Scan** tab: add a scan list named `FIRE SCAN`.
2. **Add channel**: `CO FIRE`, `MUTUAL 1`, `MUTUAL 2`, `CLUB RPT`.
3. Priority 1: **Channel**, `CO FIRE`. Revert channel: **Selected + Talkback**.
4. **Zone** tab: pick the zone you use most and set its **Scan list** to `FIRE SCAN` (instead of "This zone's own
   channels").
5. Write.

Now when you scan from that zone, the radio sweeps the four channels and checks `CO FIRE` every 2 seconds. If someone
talks on `MUTUAL 2` and you press PTT, you answer on `MUTUAL 2`.

## The "every scan" settings

On the Scan tab:

- **Resume after transmit**: PTT during a scan pauses it instead of ending it. The scan starts again by itself a few
  seconds after the conversation ends (5 seconds by default, 0 = PTT ends the scan).
- **Scan display**: **Static** keeps the channel you started on on the screen while the scan searches (it changes only
  when the scan stops on a call), or **Each channel** shows every channel as it goes by.

## List or zone, on the radio

Give **Scan: list / zone** to a key (Settings > Keys). Each press switches the next scan between the zone's scan list
and the zone's own channels.

## Scanning a P25 trunked zone

A trunked radio can't leave its control channel to check other channels. So when you scan on a P25 trunked channel,
RadioWorks does what a Harris or other professional trunked radio does:

- It **stays on the control channel** and follows every talkgroup in the zone (or the zone's scan list) that belongs to
  the same system.
- The screen title shows **the channel of the talkgroup that is talking**, so you know "FD TAC 1" is talking even
  though you started on "LE DISPATCH".
- Conventional channels in the zone are not scanned at the same time. One receiver can't watch both.
- Turn off a talkgroup's Scan Add to leave it out.

## Scanning tips

- Put the channels you care about most as priority, not just first in the list.
- Turn on [Digital monitor](04-dmr.md#digital-monitor) before you scan DMR to stop on every talkgroup, not just yours.
- If the scan stops on the same noise over and over, raise the squelch or set [Receive sensitivity](09-audio.md#receive-sensitivity).
