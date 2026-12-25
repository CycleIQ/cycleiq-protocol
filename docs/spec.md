# CycleIQ protocol v1: specification

What the CycleIQ ESC and the Peak display say to each other over CAN in
protocol v1.0.0, and how each side behaves. Agreed with Dawid on 2026-12-15;
the decisions behind it are in
[ADR 0012](https://github.com/CycleIQ/.github/blob/main/docs/adr/0012-protocol-v1-design.md).
How the library, the DBC, the generated code and the conformance vectors fit
together is in [`architecture.md`](architecture.md).

**Status: design.** Only the DBC and the code generated from it exist so far;
v0.1.0 (in the [README](../README.md)) is what both consumers run today.
[`dbc/cycleiq.dbc`](../dbc/cycleiq.dbc), written from section
[Frames](#frames), is the truth for layout; the generated `docs/protocol.md`
will replace that section. The rest of this file stays the behaviour spec.

When this file and the code disagree, the code wins and this file gets fixed.

## Contents

- [Bus](#bus)
- [CAN IDs](#can-ids)
- [Versions and compatibility](#versions-and-compatibility)
- [Who owns what](#who-owns-what)
- [Session: boot, heartbeat, info, OFF](#session-boot-heartbeat-info-off)
- [Ride commands](#ride-commands)
- [Walk](#walk)
- [Telemetry and freshness](#telemetry-and-freshness)
- [Config channel](#config-channel)
- [Tuning log](#tuning-log)
- [Frames](#frames)
- [Enums](#enums)
- [Bus load](#bus-load)
- [Reserved for later](#reserved-for-later)
- [Fail-safe summary](#fail-safe-summary)

## Bus

- **Classic CAN 2.0B at 500 kbit/s.** The ESC (STM32F4, VESC) has no CAN-FD.
  500 kbit/s is VESC's `CAN_BAUD_500K`, the boards' default
  (`APPCONF_CAN_BAUD_RATE 2`), and the display's TWAI setting.
- **29-bit extended IDs** only. The library ignores standard-ID frames.
- **Every v1 frame is 8 bytes (DLC 8).** Unused bits are reserved: senders
  write 0, readers ignore them. A later minor version can use reserved bits
  without changing any frame's length.
- **Little-endian (Intel) signals.** Bit numbers in [Frames](#frames) count
  from the least significant bit of byte 0, as the DBC does.

## CAN IDs

```
 28  27 26..24 23..16  15..8    7..0
 0   0  prio   0xC1    source   message
```

`id = (priority << 24) | (0xC1 << 16) | (source_node << 8) | message`

| Field | Bits | Meaning |
| --- | --- | --- |
| priority | 26..24 | 0 (most urgent) to 7. A lower ID wins arbitration. Bits 28..27 are 0. |
| block | 23..16 | always `0xC1`: marks a CycleIQ frame |
| source | 15..8 | the node that sends the frame |
| message | 7..0 | the message number, unique across all nodes |

**Why a block above VESC's IDs.** VESC decodes every extended frame it sees
as `controller_id = id & 0xFF` and `packet = id >> 8`. With `0xC1` in bits
23..16, `id >> 8` is at least `0xC100`, far beyond any VESC packet number, so
VESC never acts on a CycleIQ frame, whatever packets upstream adds later. The
ESC's `hal_can` still claims CycleIQ frames before VESC sees them and passes
everything else on (CycleIQ/bldc#41).

**Why source addressing.** Telemetry is a broadcast, and a later node (a BMS,
the companion app's bridge) is one more source. Every message number belongs
to exactly one sender.

### Nodes

| Node | Source byte |
| --- | --- |
| Display | `0x6A` |
| ESC | `0x6B` |
| Reserved for later CycleIQ nodes (BMS, ...) | `0x60`–`0x69`, `0x6C`–`0x6F` |

### Priorities

| Priority | Used for |
| --- | --- |
| 0 | heartbeat, OFF, ride commands, walk |
| 1 | state |
| 2 | live |
| 3 | rider, battery, thermals, counters, info |
| 4 | config channel |
| 5 | reserved |
| 6 | tuning log |
| 7 | reserved for bulk transfers (ESC firmware update, later) |

### Message numbers

| Range | Sender | Use |
| --- | --- | --- |
| `0x00` | none | never used |
| `0x01`–`0x0F` | display | session and ride commands |
| `0x10`–`0x2F` | ESC | telemetry |
| `0x30`–`0x3F` | both | config channel |
| `0x40`–`0x4F` | ESC | diagnostics (tuning log) |
| `0x50`–`0x6F` | | reserved: ESC firmware update over CAN (later) |
| `0x70`–`0x7F` | | reserved: pin capability table and role config (later) |
| `0x80`–`0xFF` | | reserved |

## Versions and compatibility

The protocol version is `MAJOR.MINOR.PATCH`, tagged in this repo
([CHANGELOG](../CHANGELOG.md)). On the wire each side sends its
`MAJOR.MINOR` (the display in the [heartbeat](#heartbeat-0x00c16a01), the ESC
in [info](#info-0x03c16b16) page 0).

- **Major:** anything an older build would misread: a changed ID, length,
  bit position, scale, range or meaning, a removed frame, or a new value in a
  closed enum. Label `protocol-breaking`.
- **Minor:** additions an older build can ignore: a new frame, a new page of
  a multiplexed frame, a field in reserved bits, a new value in an open enum,
  a new capability bit.
- **Patch:** no wire change.

Rules both sides follow:

- **Same major or nothing.** The ESC ignores heartbeats whose major differs
  from its own, so it never reaches READY and never gives assist. The display
  that reads a different major in info sends no ride command, walk or config
  request, keeps its heartbeat and OFF, and shows "update required".
- **Minor differences work.** Each side ignores frames, pages, capability
  bits and open-enum values it doesn't know.
- **Open and closed enums.** An open enum (marked in [Enums](#enums)) can grow
  in a minor version; readers accept any value and pass an unknown one through,
  and the display shows it generically ("assist limited", "fault 12"). A
  closed enum can't grow without a major bump; readers reject values outside
  it.
- **Not-available values.** Fields marked *NA* have one reserved raw value
  meaning "not available" (no sensor, not known yet). Readers turn it into a
  per-field valid flag; the display shows the field blank.

KT controllers don't speak this protocol; the display keeps its fixed KT
capability set.

## Who owns what

- The **ESC owns ride state**: gear, assist mode, ride mode (Normal or
  Mountain), walk, faults, limits and the battery's state of charge. The
  display requests changes and shows what the [state](#state-0x01c16b10)
  frame reports, never what it asked for.
- The **display owns** trips, the odometer and range, built from the ESC's
  [counters](#counters-0x03c16b15) (ADR 0008), and everything on screen.
- **Rider parameters** live in the ESC; the display reads and writes them
  through the [config channel](#config-channel). Tuner parameters (VESC Tool)
  and locked legal caps can't be reached over this protocol.

## Session: boot, heartbeat, info, OFF

```
display power-on ──HEARTBEAT──▶ ESC wakes: BOOT (new boot id)
                ◀──INFO (all pages), then telemetry──
display: major ok? ── no ──▶ "update required": heartbeat and OFF only
             │ yes
             ▼
ride commands, walk, config
             │
rider switches off ──OFF ×3──▶ ESC: assist 0, save, gate driver off, silent
```

### Boot id

- The ESC picks a new boot id (u16, 1–65535) at every BOOT, different from the
  previous boot's. 0 means "none seen" and is never a boot id.
- It appears in info page 0 and in every counters frame.
- A new boot id tells the display that the counters restarted (rebaseline
  trips, ADR 0008), and that gear, mode and ride mode were reset.

### Heartbeat

- The display sends a heartbeat every **100 ms** from power-on until it sends
  OFF, whether or not the ESC answers.
- It carries the display's protocol major and minor, a sequence number that
  goes up by 1 with each heartbeat (wrapping 255 → 0), and the ESC boot id the
  display last saw (0 before the first info frame).
- The ESC counts a heartbeat as alive only if its major matches and its
  sequence number differs from the previous one, so a stuck transmitter
  repeating one frame doesn't keep assist on.
- A heartbeat is **stale 300 ms** after the last alive one. What the ESC does
  then is ADR 0011's: hold the current state for the hold time (about 3 s),
  then zero assist (or limp-home), then OFF after about 60 s. Those times are
  ESC parameters, not protocol values.
- If the heartbeat's boot id differs from the ESC's current one for more than
  1 s, the ESC sends info again (all pages). That covers a display reboot and
  a lost info frame.

### Info

The ESC describes itself in three pages of the info frame:

| Page | Contents |
| --- | --- |
| 0 | protocol major and minor, hardware variant, boot id, parameter-layout version |
| 1 | app version (major, minor, patch), available assist modes, gear count, capability bits |
| 2 | the end of the rider parameter id range |

- The ESC sends all pages **at BOOT**, **on a sync command**, on a boot-id
  mismatch (above), and **whenever page 1 changes** (for example a sensor
  fails its self-test and a mode becomes unavailable).
- Info never goes stale within a boot id.
- The display offers only the modes in `modes_available` and only the
  features in `capabilities`.
- Until the display has page 0 with a matching major, it sends a sync command
  every 1 s and nothing else but heartbeats.

This frame plays the role of plan §4's `HELLO` in the ESC → display
direction; the heartbeat plays it in the other. There is no separate HELLO.

### OFF

- When the rider switches off, the display sends **OFF three times, 50 ms
  apart**, then stops sending anything (heartbeats included) until it is
  switched on again. OFF can't be acknowledged: the ESC goes silent.
- The ESC accepts OFF in any state, FAULT included, and from any display,
  whatever its version. It cuts assist at once, saves its state, disables the
  gate driver and stops all telemetry (ADR 0011).
- In OFF, the ESC wakes only on a **heartbeat**: it goes to BOOT with a new
  boot id. Other frames, a repeated OFF included, don't wake it.
- OFF carries a reason (rider or display auto-off) for the ESC's log.
- OFF/ON is the only thing that clears latched ESC faults.

### Lost peers

| Side | Lost when | Then |
| --- | --- | --- |
| Display loses the ESC | no ESC frame of any kind for **1 s** | blank every field and show the alert; stop walk; drop pending commands and config transactions; keep heartbeats; send sync every 1 s. When frames return with a new boot id, rebaseline counters and re-read info. |
| ESC loses the display | heartbeat stale (300 ms) | ADR 0011: hold, then zero assist, then OFF |

## Ride commands

Gear up, gear down, set assist mode, set ride mode and sync travel in one
[command](#command-0x00c16a03) frame: a sequence number, a command and an
argument.

### Sequence and echo

- The display numbers each new command 1–255 (wrapping 255 → 1; 0 is never
  sent) and keeps **one command in flight**. Further button presses wait in a
  short queue (the library's holds 4).
- The ESC remembers the sequence number of the last command it received. A
  command with the same number is a resend: it is **not applied again**, and
  the ESC repeats its answer. So a resent gear-up can't shift twice.
- The answer is the [state](#state-0x01c16b10) frame: `cmd_seq` is the last
  command's number and `cmd_result` its result. The ESC sends a state frame
  in the tick after each command, even if nothing changed. After BOOT both are
  0 (none).
- The display resends the in-flight command every **100 ms** until a state
  frame echoes its number, up to **5 times**. Then it drops the command
  (the rider can press again) and moves on to the next.
- There is no other acknowledgement frame for ride commands.

### When the ESC accepts a command

| Command | Accepted |
| --- | --- |
| gear up, gear down | in READY; saturates at 0 and the gear count (`AT_LIMIT`) |
| set mode | in READY, and only a mode in `modes_available` |
| set ride mode: Normal | in any state but OFF (less assist is always allowed) |
| set ride mode: Mountain | only within **5 s of BOOT** and before any gear or set-mode command has been received (ADR 0009, ADR 0011), in BOOT, SELFTEST or READY |
| sync | in any state but OFF; the ESC sends info (all pages) and every telemetry frame once |

- A gear-up, gear-down or set-mode command closes the Mountain window even if
  it is rejected.
- Rejected commands leave the ESC's state unchanged and report why
  ([command result](#command-result)).
- The display sends the boot combo's Mountain request as its first ride
  command after it has a compatible info page 0, resending by the rules
  above. The ESC wakes on the display's first heartbeat, so the 5 s window
  starts at about the display's power-on.
- Only a display that has a compatible info page 0 sends ride commands
  ([versions](#versions-and-compatibility)).

## Walk

- While the walk button is held, the display sends a [walk](#walk-0x00c16a04)
  frame every **100 ms**, with a counter that goes up by 1 each frame
  (wrapping 255 → 0). On release it just stops.
- The ESC treats walk as requested while frames with a changing counter keep
  arriving, and drops it **300 ms** after the last one (ADR 0011). Walk is
  never latched by the protocol.
- `walk_active` in the state frame is the truth; the display shows that.
- The display stops sending walk frames when it has lost the ESC.

## Telemetry and freshness

| Frame | Sent | Period | Stale after |
| --- | --- | --- | --- |
| [state](#state-0x01c16b10) | periodically, on any change and after each command | 500 ms | 1.5 s |
| [live](#live-0x02c16b11) | periodically | 50 ms | 150 ms |
| [rider](#rider-0x03c16b12) | periodically | 100 ms | 300 ms |
| [battery](#battery-0x03c16b13) | periodically | 1 s | 3 s |
| [thermals](#thermals-0x03c16b14) | periodically | 1 s | 3 s |
| [counters](#counters-0x03c16b15) | every page once per period | 1 s | 3 s, per page |
| [info](#info-0x03c16b16) | at BOOT, on sync, on boot-id mismatch, on change | none | never within a boot id |
| [tuning log](#tuning-log-0x06c16b40) | when enabled (tuner parameter, default off) | 20 ms (3 pages per sample) | not tracked |

- "Stale after" is three periods. Past it, the display blanks that frame's
  fields; it doesn't show an old value.
- On a sync command the ESC sends every frame once, then resumes its
  schedule.
- The ESC sends no telemetry in OFF.
- The ESC sends at most two frames per 1 ms control tick (its own budget,
  shared with the tuning log), so the periods are nominal: within one tick.

## Config channel

The display reads, writes and describes **rider parameters** by id. The ids
come from the ESC's generated rider index (CycleIQ/bldc#29, CycleIQ/bldc#66):
stable u16 numbers from 0 up to `rider_param_id_end` (info page 2). An id is
never reused; a retired one answers `UNKNOWN_ID`. Tuner and locked parameters
are not in the index, so this channel can't name them.

### Values

Every value is a signed 32-bit integer in the parameter's own scale: the
shown value is `value / 10^decimals`. A speed limit of 25.0 km/h with
`decimals` 1 is sent as 250. No floats cross the wire.

`DESCRIBE` tells the display how to show and edit a parameter:

| Field | Meaning |
| --- | --- |
| `kind` | integer, enum (value is an index; labels come from the display's string table, keyed by parameter id) or bool. Closed. |
| `decimals` | 0–6 |
| `unit` | a unit code ([Enums](#config-unit)); the display formats it |
| `flags` | bit 0: applies at the next OFF/ON; bit 1: can change only at standstill |
| `min`, `max` | the valid range, in the same scale as the value |

Names come from the display's string table, keyed by parameter id. The
parameter-layout version in info page 0 changes whenever the rider index does,
so the display can cache descriptions per layout version.

### Transactions

```
display                           ESC
CFG_REQ  READ     id, txn  ──▶
                           ◀──  CFG_RSP READ      id, txn, status, value
CFG_REQ  WRITE    id, txn, value ──▶
                           ◀──  CFG_RSP WRITE     id, txn, status, value now in force
CFG_REQ  DESCRIBE id, txn  ──▶
                           ◀──  CFG_RSP DESC_META id, txn, status, kind, decimals, unit, flags
                           ◀──  CFG_RSP DESC_MIN  id, txn, status, min
                           ◀──  CFG_RSP DESC_MAX  id, txn, status, max
```

- The display keeps **one transaction in flight**, numbered 1–15 (`txn`,
  wrapping 15 → 1).
- If the full response hasn't arrived after **200 ms**, the display resends
  the same request (same `txn`), up to **3 times**, then reports a timeout.
- The ESC remembers its last request and response. A request identical to
  the last one (same `txn`, op, id and value) gets the same response again
  without being re-applied.
- `DESCRIBE` with a status other than `OK` answers with `DESC_META` only.
- **A write answered `OK`** was validated with the same rules as VESC Tool's
  writes, applied (at once, or at the next OFF/ON if flag bit 0 is set) and
  queued for storage in the ESC's EEPROM. If storing fails later, the ESC
  sends an unsolicited `CFG_RSP WRITE` with `txn` 0 and status
  `STORE_FAILED` for that id; the display shows that the change wasn't
  saved.
- The ESC answers config requests in any state but OFF, and only from a
  display whose heartbeat is alive (same major).

Statuses are in [Enums](#config-status).

## Tuning log

An opt-in stream for tuning sessions and, later, ride-replay tests. A tuner
parameter in the ESC turns it on (default off); capability bit 1 says it is
on.

- Each sample is three pages of the [tuning log](#tuning-log-0x06c16b40)
  frame, sent in page order, with the same `sample` number (wrapping
  255 → 0).
- 50 samples per second (150 frames/s). It shares the ESC's two-frames-per-tick
  budget; the regular telemetry keeps its periods.
- A consumer drops a sample unless all three pages arrived.
- The display doesn't need it; capture tools do.

## Frames

The layout the DBC is written from. Every frame is 8 bytes. "Bits" gives
`start|length` in DBC little-endian numbering. Ranges are what readers accept;
a value outside them makes the reader reject the whole frame. *NA* marks the
not-available value.

### Display → ESC

#### Heartbeat `0x00C16A01`

Priority 0, every 100 ms.

| Signal | Bits | Type | Range | Meaning |
| --- | --- | --- | --- | --- |
| `proto_major` | 0\|8 | u8 | any | display's protocol major |
| `proto_minor` | 8\|8 | u8 | any | display's protocol minor |
| `seq` | 16\|8 | u8 | any | +1 per heartbeat, wraps 255 → 0 |
| `esc_boot_id` | 24\|16 | u16 | any | the ESC boot id the display last saw; 0 = none |

#### OFF `0x00C16A02`

Priority 0, three times on switch-off.

| Signal | Bits | Type | Range | Meaning |
| --- | --- | --- | --- | --- |
| `reason` | 0\|8 | u8 | open enum | [OFF reason](#off-reason) |

#### Command `0x00C16A03`

Priority 0, on a button press; resent as in [Ride commands](#ride-commands).

| Signal | Bits | Type | Range | Meaning |
| --- | --- | --- | --- | --- |
| `seq` | 0\|8 | u8 | 1–255 | command number |
| `cmd` | 8\|8 | u8 | open enum | [command](#command) |
| `arg` | 16\|8 | u8 | any | the command's argument: a mode for set mode, a ride mode for set ride mode, 0 otherwise |

#### Walk `0x00C16A04`

Priority 0, every 100 ms while walk is held.

| Signal | Bits | Type | Range | Meaning |
| --- | --- | --- | --- | --- |
| `counter` | 0\|8 | u8 | any | +1 per frame, wraps 255 → 0 |

#### Config request `0x04C16A30`

Priority 4. Multiplexed by `op`.

| Signal | Bits | Type | Range | Pages | Meaning |
| --- | --- | --- | --- | --- | --- |
| `op` | 0\|4 | mux | 0–2 | all | [config request op](#config-request-op) |
| `txn` | 4\|4 | u4 | 1–15 | all | transaction number |
| `param_id` | 8\|16 | u16 | any | all | rider parameter id |
| `value` | 24\|32 | i32 | any | `WRITE` | the new value |

### ESC → display

#### State `0x01C16B10`

Priority 1, every 500 ms, on any change and after each command.

| Signal | Bits | Type | Range | Meaning |
| --- | --- | --- | --- | --- |
| `gear` | 0\|4 | u4 | 0–15 | applied gear; 0 = no assist |
| `mode` | 4\|4 | u4 | open enum | applied [assist mode](#assist-mode) |
| `ride_mode` | 8\|2 | u2 | closed: 0–1 | [ride mode](#ride-mode) |
| `walk_active` | 10\|1 | bool | | walk is driving the motor |
| `brake` | 11\|1 | bool | | brake input active (0 when no brake input is fitted) |
| `throttle` | 12\|1 | bool | | throttle active; reserved, always 0 in v1 |
| `power_state` | 13\|3 | u3 | closed: 0–5 | [power state](#power-state) |
| `limit_reason` | 16\|8 | u8 | open enum | [assist-limited reason](#assist-limited-reason) |
| `faults` | 24\|16 | u16 | open bits | [latched faults](#fault-bits) |
| `vesc_fault` | 40\|8 | u8 | any | VESC's `mc_fault_code`, 0 = none |
| `cmd_seq` | 48\|8 | u8 | any | number of the last command received; 0 = none since BOOT |
| `cmd_result` | 56\|4 | u4 | open enum | its [result](#command-result) |

#### Live `0x02C16B11`

Priority 2, every 50 ms.

| Signal | Bits | Type | Unit | Range | Meaning |
| --- | --- | --- | --- | --- | --- |
| `speed_ckph` | 0\|16 | u16 | 0.01 km/h | 0–15000, NA `0xFFFF` | displayed speed (wheel sensor when fresh, else motor) |
| `power_w` | 16\|16 | i16 | W | any | battery power, positive when drawing |
| `battery_current_da` | 32\|16 | i16 | 0.1 A | any | battery current, positive when drawing |
| `motor_current_da` | 48\|16 | i16 | 0.1 A | any | motor phase current |

#### Rider `0x03C16B12`

Priority 3, every 100 ms.

| Signal | Bits | Type | Unit | Range | Meaning |
| --- | --- | --- | --- | --- | --- |
| `cadence_rpm` | 0\|8 | u8 | rpm | 0–250, NA `0xFF` | crank cadence |
| `torque_dnm` | 8\|16 | u16 | 0.1 Nm | 0–5000, NA `0xFFFF` | rider torque |
| `rider_power_w` | 24\|16 | u16 | W | 0–5000, NA `0xFFFF` | rider power from torque and cadence |
| `pedalling` | 40\|1 | bool | | | the ESC considers the rider pedalling |
| `backwards` | 41\|1 | bool | | | pedalling backwards (2-wire PAS only) |

#### Battery `0x03C16B13`

Priority 3, every 1 s.

| Signal | Bits | Type | Unit | Range | Meaning |
| --- | --- | --- | --- | --- | --- |
| `soc_pct` | 0\|8 | u8 | % | 0–100, NA `0xFF` | state of charge (ESC-owned, ADR 0011) |
| `voltage_cv` | 8\|16 | u16 | 0.01 V | 0–20000 | battery voltage |

#### Thermals `0x03C16B14`

Priority 3, every 1 s.

| Signal | Bits | Type | Unit | Range | Meaning |
| --- | --- | --- | --- | --- | --- |
| `motor_c` | 0\|8 | i8 | °C | −40–127, NA −128 | motor temperature |
| `fet_c` | 8\|8 | i8 | °C | −40–127, NA −128 | controller (FET) temperature |

#### Counters `0x03C16B15`

Priority 3, each page once per second. Multiplexed by `counter`. All counters
start at 0 at BOOT and only go up within a boot id (ADR 0008).

| Signal | Bits | Type | Unit | Pages | Meaning |
| --- | --- | --- | --- | --- | --- |
| `counter` | 0\|8 | mux | | 0–4 | which counter |
| `boot_id` | 8\|16 | u16 | | all | 1–65535 |
| `distance_m` | 24\|32 | u32 | m | 0 | wheel distance |
| `energy_drawn_mwh` | 24\|32 | u32 | mWh | 1 | energy drawn from the battery |
| `energy_regen_mwh` | 24\|32 | u32 | mWh | 2 | energy regenerated (0 in v1: no regen) |
| `charge_drawn_mah` | 24\|32 | u32 | mAh | 3 | charge drawn |
| `charge_regen_mah` | 24\|32 | u32 | mAh | 4 | charge regenerated (0 in v1) |

#### Info `0x03C16B16`

Priority 3, as in [Info](#info). Multiplexed by `page`.

| Signal | Bits | Type | Pages | Meaning |
| --- | --- | --- | --- | --- |
| `page` | 0\|8 | mux | 0–2 | |
| `proto_major` | 8\|8 | u8 | 0 | ESC's protocol major |
| `proto_minor` | 16\|8 | u8 | 0 | ESC's protocol minor |
| `hw_variant` | 24\|8 | u8 | 0 | [hardware variant](#hardware-variant), open enum |
| `boot_id` | 32\|16 | u16 | 0 | 1–65535 |
| `param_layout` | 48\|16 | u16 | 0 | parameter-layout version from the ESC's generator |
| `app_major` | 8\|8 | u8 | 1 | ESC app version |
| `app_minor` | 16\|8 | u8 | 1 | |
| `app_patch` | 24\|8 | u8 | 1 | |
| `modes_available` | 32\|8 | u8 | 1 | bit *n* set: [assist mode](#assist-mode) *n* is available |
| `gear_count` | 40\|8 | u8 | 1 | 1–15; highest gear (5 in v1). Gear 0 always exists. |
| `capabilities` | 48\|16 | u16 | 1 | [capability bits](#capability-bits) |
| `rider_param_id_end` | 8\|16 | u16 | 2 | one past the highest rider parameter id |

#### Config response `0x04C16B31`

Priority 4. Multiplexed by `op`.

| Signal | Bits | Type | Range | Pages | Meaning |
| --- | --- | --- | --- | --- | --- |
| `op` | 0\|4 | mux | 0–4 | all | [config response op](#config-response-op) |
| `txn` | 4\|4 | u4 | 0–15 | all | the request's `txn`; 0 = unsolicited |
| `param_id` | 8\|16 | u16 | any | all | |
| `status` | 24\|8 | u8 | open enum | all | [config status](#config-status) |
| `read_value` | 32\|32 | i32 | any | `READ` | the value |
| `write_value` | 32\|32 | i32 | any | `WRITE` | the value now in force |
| `kind` | 32\|8 | u8 | closed: 0–2 | `DESC_META` | [config kind](#config-kind) |
| `decimals` | 40\|8 | u8 | 0–6 | `DESC_META` | |
| `unit` | 48\|8 | u8 | open enum | `DESC_META` | [config unit](#config-unit) |
| `flags` | 56\|8 | u8 | open bits | `DESC_META` | bit 0 applies at OFF/ON; bit 1 standstill only |
| `min` | 32\|32 | i32 | any | `DESC_MIN` | |
| `max` | 32\|32 | i32 | any | `DESC_MAX` | |

#### Tuning log `0x06C16B40`

Priority 6, three pages per sample at 50 Hz when enabled. Multiplexed by
`page`.

| Signal | Bits | Type | Unit | Pages | Meaning |
| --- | --- | --- | --- | --- | --- |
| `page` | 0\|8 | mux | | 0–2 | |
| `sample` | 8\|8 | u8 | | all | sample number, wraps 255 → 0 |
| `cadence_rpm` | 16\|8 | u8 | rpm | 0 | NA `0xFF` |
| `torque_dnm` | 24\|16 | u16 | 0.1 Nm | 0 | NA `0xFFFF` |
| `speed_ckph` | 40\|16 | u16 | 0.01 km/h | 0 | speed used for the cut-off; NA `0xFFFF` |
| `flags` | 56\|8 | u8 | | 0 | bit 0 pedalling, bit 1 brake, bit 2 walk active |
| `f_e4` | 16\|16 | u16 | 1/10000 | 1 | the mode's `f`, 0–10000 |
| `phase_target_da` | 32\|16 | i16 | 0.1 A | 1 | ramped phase-current target |
| `battery_target_da` | 48\|16 | i16 | 0.1 A | 1 | ramped battery-current target |
| `phase_cmd_da` | 16\|16 | i16 | 0.1 A | 2 | final phase-current command |
| `limit_scale_e4` | 32\|16 | u16 | 1/10000 | 2 | lowest limiter scale, 0–10000 |
| `bound` | 48\|8 | u8 | | 2 | 0 phase target bound, 1 battery limit bound (open) |
| `limit_reason` | 56\|8 | u8 | | 2 | [assist-limited reason](#assist-limited-reason) |

## Enums

Numbers are stable. "Open" enums can gain values in a minor version
([rules](#versions-and-compatibility)).

#### Command

Open. `1` gear up, `2` gear down, `3` set mode (`arg` = [assist
mode](#assist-mode)), `4` set ride mode (`arg` = [ride mode](#ride-mode)),
`5` sync. The ESC answers an unknown command with `INVALID`.

#### Command result

Open. `0` none (no command since BOOT), `1` applied, `2` at limit (gear
already at 0 or the top; nothing changed), `3` unavailable (mode not in
`modes_available`), `4` outside window (Mountain after the window), `5` not
ready (the ESC isn't in a state that accepts it), `6` invalid (unknown
command or argument).

#### Assist mode

Open. `0` PAS, `1` TORQUE, `2` HYBRID (post-v1; never advertised in v1).
Matches CycleIQ/bldc#42.

#### Ride mode

Closed. `0` Normal, `1` Mountain.

#### Power state

Closed. `0` BOOT, `1` SELFTEST, `2` READY, `3` HOLD, `4` DEGRADED, `5` FAULT.
OFF is never reported: the ESC is silent in OFF. Matches the ESC's state
machine.

#### Assist-limited reason

Open. `0` none, `1` speed limit, `2` battery limit, `3` motor thermal, `4` FET
thermal, `5` low voltage, `6` stall, `7` traction, `8` wheel sensor lost, `9`
motor temperature unknown. The lowest active limiter is reported. Matches
CycleIQ/bldc#45.

#### Fault bits

Open bits. Bit `0` output not finite, `1` input fault, `2` sensor fault (the
selected mode's input), `3` stuck torque, `4` Hall fault, `5` VESC fault (see
`vesc_fault`). Faults latch until OFF/ON. Matches CycleIQ/bldc#46.

#### Capability bits

Open bits. Bit `0` config channel, `1` tuning log on, `2` brake input fitted,
`3` throttle fitted (always 0 in v1), `4` cadence sensor fitted, `5` torque
sensor fitted, `6` wheel speed sensor fitted.

#### Hardware variant

Open. `0` unknown, `1` `cycleiq_mini`, `2` `cycleiq_75_100`.

#### OFF reason

Open. `0` rider, `1` display auto-off.

#### Config request op

Closed. `0` READ, `1` WRITE, `2` DESCRIBE.

#### Config response op

Closed. `0` READ, `1` WRITE, `2` DESC_META, `3` DESC_MIN, `4` DESC_MAX.

#### Config status

Open. `0` OK, `1` unknown id (or retired), `2` not writable, `3` out of range,
`4` not now (for example a standstill-only parameter while moving), `5` busy,
`6` store failed, `7` bad request.

#### Config kind

Closed. `0` integer, `1` enum, `2` bool.

#### Config unit

Open. `0` none, `1` mm, `2` km/h, `3` A, `4` Ah, `5` V, `6` %, `7` s, `8` rpm,
`9` Nm, `10` W.

## Bus load

At 500 kbit/s, an 8-byte extended frame takes at most 160 bits (with worst-case
bit stuffing), 320 µs.

| Traffic | Frames/s | Load |
| --- | --- | --- |
| Riding: heartbeat 10, live 20, rider 10, counters 5, state 2, battery 1, thermals 1 | 49 | 1.6 % |
| + walk held (10) | 59 | 1.9 % |
| + tuning log (150) | 209 | 6.7 % |

Commands, config transactions and sync bursts are occasional and add little.
The ESC sends 39 frames/s while riding, 189 with the tuning log, against its
budget of two per 1 ms tick (2000/s).

## Reserved for later

Room is kept, nothing is designed:

- **ESC firmware update over CAN** (plan §4): message numbers `0x50`–`0x6F`,
  priority 7. Its own `protocol-change` issue.
- **Pin capability table and role config** (companion app): `0x70`–`0x7F`.
- **BMS over CAN:** its own source node from the reserved range. A VESC-style
  BMS uses VESC's own packets, which stay below the `0xC1` block.
- **Throttle:** the `throttle` bit in state and capability bit 3.
- **HYBRID mode:** assist mode 2.

## Fail-safe summary

| Situation | ESC | Display |
| --- | --- | --- |
| Malformed frame (wrong ID, length, range, closed-enum value) | reader rejects it; nothing changes | reader rejects it; the field keeps going stale |
| Heartbeat stops or repeats one sequence number | hold, then zero assist, then OFF (ADR 0011) | |
| Different protocol major | ignores its heartbeats: never READY, no assist | no ride commands, walk or config; "update required" |
| A telemetry frame goes stale | | its fields show blank |
| No ESC frame for 1 s | | "controller lost"; walk stops; commands dropped |
| Walk frames stop | walk dropped after 300 ms | |
| Command resent | not applied twice; same answer | resends until echoed, at most 5 times |
| Mountain requested late | rejected (`OUTSIDE_WINDOW`); stays Normal | shows Normal, as reported |
| OFF lost on the bus | display silent: hold, zero assist, OFF after about 60 s | sent three times |
