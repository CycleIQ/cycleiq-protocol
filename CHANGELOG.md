# Changelog

All notable changes to the CycleIQ CAN protocol are recorded here. The format
follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions
follow [Semantic Versioning](https://semver.org/spec/v2.0.0.html) applied to
the wire format:

- **major**: an incompatible wire change (label `protocol-breaking`)
- **minor**: a backward-compatible wire addition, such as a new frame
- **patch**: no wire change (library fixes, refactors, docs)

Which ESC and display versions speak which protocol version is in
[`docs/compatibility.md`](docs/compatibility.md).

## [Unreleased]

## [1.0.0] - 2026-12-28

**Breaking:** protocol v1 replaces the whole wire format. A v1 device and a
v0.1.0 device don't understand each other. Every frame is in
[`docs/protocol.md`](docs/protocol.md), and how each side behaves in
[`docs/spec.md`](docs/spec.md).

### Added

- **Breaking:** v1 CAN IDs: `(priority << 24) | (0xC1 << 16) | (source << 8) |
  message`, with the sender's node instead of the destination. Every frame is 8
  bytes and little-endian. `cycleiq_msg_of()` maps an ID to its message.
- Frames, display → ESC, each with a `cycleiq_build_*` and a `cycleiq_read_*`
  (layout in [`docs/protocol.md`](docs/protocol.md)):
  - `0x00C16A01` heartbeat: protocol major and minor, sequence number, the ESC
    boot id last seen
  - `0x00C16A02` OFF: reason
  - `0x00C16A03` command: sequence number, command, argument
  - `0x00C16A04` walk: counter
  - `0x04C16A30` config request: read, write or describe one rider parameter,
    with a transaction number, the parameter's id and, to write, the new value
- Telemetry frames, ESC → display. A field the ESC can't measure is sent as its
  NA value; in the C structs, `<field>_valid` is then false:
  - `0x01C16B10` state: gear, assist mode, ride mode, walk, brake and throttle
    flags, power state, assist-limited reason, faults, VESC fault code, and the
    last command's sequence number and result
  - `0x02C16B11` live: speed (or NA), power, battery and motor current
  - `0x03C16B12` rider: cadence, torque and rider power (each or NA), pedalling
    and backwards flags
  - `0x03C16B13` battery: charge % (or NA), voltage
  - `0x03C16B14` thermals: motor and FET °C (each or NA)
- Multiplexed frames, ESC → display, one page per frame. In C, one struct holds
  every page's fields and a constant names each page; a reader sets only the
  fields of the page it read, and rejects a page it doesn't know. A config
  frame's page is its op:
  - `0x03C16B15` counters: the ESC boot id with distance, energy drawn, energy
    regenerated, charge drawn or charge regenerated
  - `0x03C16B16` info: protocol version, hardware variant, boot id and
    parameter-layout version; app version, available assist modes, gear count
    and capabilities; the end of the rider parameter ids
  - `0x04C16B31` config response: the request's transaction number (0 =
    unsolicited), parameter id and status, with the value read, the value in
    force after a write, or the parameter's description (kind, decimals, unit
    and flags; min; max)
  - `0x06C16B40` tuning log (opt-in): sample number with cadence, torque and
    speed (each or NA) and flags; `f`, phase and battery current targets; phase
    current command, limiter scale, bound and assist-limited reason
- `dbc/cycleiq.dbc`: the layout of every frame, for CAN tools as well. The C
  codec and `docs/protocol.md` are generated from it.
- Constants for every v1 enum and bit field, and for the protocol version.
- `cycleiq_link.h`, with the timing of `docs/spec.md`: `cycleiq_fresh_t` for the
  display (stale telemetry, lost ESC, new boot id) and `cycleiq_alive_t` for the
  ESC (heartbeat, walk, when to send info again).
- Ride command sequencing in `cycleiq_link.h`: `cycleiq_cmd_tx_t` for the
  display (numbering, queue, resends, the answer or a timeout) and
  `cycleiq_cmd_rx_t` for the ESC (each command applied once, its answer kept for
  the state frame).
- Config transactions in `cycleiq_link.h`: `cycleiq_cfg_client_t` for the
  display (numbering, resends, the full answer or a timeout, a write that wasn't
  saved) and `cycleiq_cfg_server_t` for the ESC (each request handled once, its
  answer repeated for a resend).
- `vectors/cycleiq_vectors.{h,c}`: `cycleiq_vectors_run()` checks every reader
  and builder against the conformance vectors, for the host tests of this repo
  and of each consumer.

### Changed

- **Breaking:** the bus runs at 250 kbit/s instead of 500, so that a CAN torque
  sensor can share it
  ([ADR 0013](https://github.com/CycleIQ/.github/blob/main/docs/adr/0013-can-bus-at-250-kbit.md)).
  Every device on the bus has to change together.
- The library builds from `src/*.c` and `gen/*.c`; `CMakeLists.txt` and
  `cycleiq_protocol.mk` list both. Only `include/` is on the include path.

### Removed

- **Breaking:** the v0.1.0 frames, with their builders and readers,
  `cycleiq_frame_init()`, `cycleiq_frame_is_for_node()`, `cycleiq_frame_type()`,
  the `CYCLEIQ_CAN_FRAME_ID()` ID macros and the `CYCLEIQ_DISPLAY_CAN_ID` and
  `CYCLEIQ_ESC_CAN_ID` node constants.

## [0.1.0] - 2026-12-13

The baseline: the first tagged version, naming the wire format that both
consumers already pin (commit `a31c8f3`). The code is unchanged on the wire
since then; later commits only reformatted it with `clang-format` and added CI
and docs.

### Added

- Classic CAN with 29-bit extended IDs: `id = (destination << 8) | type`.
  Display node `0x6A`, ESC node `0x6B`. Multi-byte values are big-endian.
- Commands, display → ESC (`0x6Bxx`):
  - `0x01` gear up, `0x02` gear down (len 0)
  - `0x03` set support mode (len 1): `0` PAS, `1` torque
  - `0x04` set ride mode (len 1): `0` normal, `1` mountain
  - `0x05` set walk (len 1): `0` off, `1` on
  - `0x06` sync request (len 0): the ESC publishes every telemetry frame
  - `0x07` set controller enabled (len 1): `0` disabled, `1` enabled
- Telemetry, ESC → display (`0x6Axx`):
  - `0x10` state (len 5): gear, support mode, ride mode, walk active,
    controller enabled
  - `0x11` live (len 4): speed u16 centi-km/h, power i16 W
  - `0x12` thermals (len 2): motor °C i8, controller °C i8
  - `0x13` battery (len 3): charge % u8 (0..100), voltage u16 centivolts
- C11 library (`cycleiq_protocol.h`) with a builder and a reader per frame.
  Readers reject a frame unless destination node, type, exact length and every
  value range match. Consumable as an ESP-IDF component (`CMakeLists.txt`) or
  a Make include (`cycleiq_protocol.mk`).
- Host tests (`make -C tests run`), CI with gcc and clang, sanitizers and a
  `clang-format` check.

[Unreleased]: https://github.com/CycleIQ/cycleiq-protocol/compare/v1.0.0...HEAD
[1.0.0]: https://github.com/CycleIQ/cycleiq-protocol/releases/tag/v1.0.0
[0.1.0]: https://github.com/CycleIQ/cycleiq-protocol/releases/tag/v0.1.0
