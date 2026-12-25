# CycleIQ Protocol

The CAN contract between the CycleIQ ESC ([`bldc`](https://github.com/CycleIQ/bldc))
and the Peak display ([`peak`](https://github.com/CycleIQ/peak)), as a small
C11 library. It builds and parses `cycleiq_frame_t` values; each device sends
and receives them through its own CAN driver. The library does no I/O and no
allocation.

Agents: read [`AGENTS.md`](AGENTS.md) before changing anything.

## Frames

Classic CAN with 29-bit extended IDs. The **destination** node is in ID bits
8..15 and the packet type in bits 0..7:
`id = (destination << 8) | type` (`CYCLEIQ_CAN_FRAME_ID()`).

| Node | ID |
| --- | --- |
| Display | `0x6A` (`CYCLEIQ_DISPLAY_CAN_ID`) |
| ESC | `0x6B` (`CYCLEIQ_ESC_CAN_ID`) |

Multi-byte values are **big-endian**. Readers reject a frame unless its
destination node, type, exact length and every value range match.

### Commands (display → ESC)

| Type | CAN ID | Name | Len | Payload |
| --- | --- | --- | --- | --- |
| `0x01` | `0x6B01` | Gear up | 0 | none |
| `0x02` | `0x6B02` | Gear down | 0 | none |
| `0x03` | `0x6B03` | Set support mode | 1 | `[0]` mode: `0` PAS, `1` torque |
| `0x04` | `0x6B04` | Set ride mode | 1 | `[0]` mode: `0` normal, `1` mountain |
| `0x05` | `0x6B05` | Set walk | 1 | `[0]` `0` off, `1` on |
| `0x06` | `0x6B06` | Sync request | 0 | none; the ESC publishes every telemetry frame at once |
| `0x07` | `0x6B07` | Set controller enabled | 1 | `[0]` `0` disabled, `1` enabled |

### Telemetry (ESC → display)

| Type | CAN ID | Name | Len | Payload |
| --- | --- | --- | --- | --- |
| `0x10` | `0x6A10` | State | 5 | `[0]` gear (u8), `[1]` support mode, `[2]` ride mode, `[3]` walk active (0/1), `[4]` controller enabled (0/1) |
| `0x11` | `0x6A11` | Live | 4 | `[0..1]` speed, u16, centi-km/h; `[2..3]` power, i16, W (signed) |
| `0x12` | `0x6A12` | Thermals | 2 | `[0]` motor °C, i8; `[1]` controller °C, i8 |
| `0x13` | `0x6A13` | Battery | 3 | `[0]` charge %, u8, 0..100; `[1..2]` voltage, u16, centivolts |

The state frame is authoritative for the applied gear, modes and walk state;
the display shows what the ESC reports, not what it asked for.

This table is hand-written from `include/cycleiq_protocol.h` and must be
updated with every frame change.

**Protocol v1** (not released yet) replaces these frames. Its frame table is
[`docs/protocol.md`](docs/protocol.md), generated from
[`dbc/cycleiq.dbc`](dbc/cycleiq.dbc)
([ADR 0003](https://github.com/CycleIQ/.github/blob/main/docs/adr/0003-dbc-defined-protocol-with-generated-codecs.md));
the design is in [`docs/spec.md`](docs/spec.md) (wire format and behaviour) and
[`docs/architecture.md`](docs/architecture.md) (library, DBC, codegen,
conformance vectors).

## Using it

Add this repo as a git submodule (HTTPS URL), pinned to a release tag, then
include `cycleiq_protocol.h`.

### As an ESP-IDF component (CMake)

Put the submodule in your project's `components/` folder, named
`cycleiq_protocol`, so `CMakeLists.txt` registers it:

```sh
git submodule add https://github.com/CycleIQ/cycleiq-protocol.git \
  components/cycleiq_protocol
git -C components/cycleiq_protocol checkout v0.1.0
```

Then depend on it from the component that uses it:

```cmake
idf_component_register(SRCS "esc.c"
                       INCLUDE_DIRS "include"
                       REQUIRES cycleiq_protocol)
```

`peak` does this in `software/components/cycleiq_protocol`.

### As a Make include

`cycleiq_protocol.mk` appends the source to `APPSRC` and the header folder to
`APPINC` (the variables the VESC firmware build uses). Set
`CYCLEIQ_PROTOCOL_DIR` if the submodule isn't at `external/cycleiq-protocol`:

```make
CYCLEIQ_PROTOCOL_DIR ?= external/cycleiq-protocol
include $(CYCLEIQ_PROTOCOL_DIR)/cycleiq_protocol.mk
```

`bldc` includes it from `applications/cycleIQ/cycleIQ.mk`.

### Example

```c
#include "cycleiq_protocol.h"

cycleiq_frame_t frame;
if (cycleiq_set_walk(&frame, true)) {
  can_send_extended(frame.id, frame.data, frame.len);  /* your driver */
}

/* On receive: */
uint16_t speed_ckph;
int16_t power_w;
cycleiq_frame_from_can(&frame, rx_id, rx_data, rx_len);
if (cycleiq_read_live(&frame, &speed_ckph, &power_w)) {
  /* use the values */
}
```

## Tests

Host tests need only a C compiler and `make`:

```sh
make -C tests run
```

`AGENTS.md` lists the extra compiler and sanitizer runs that CI does, and the
Python commands that check protocol v1's DBC, generated code and conformance
vectors.

## Bench tool

`tools/bench.py` stands in for a protocol v1 display on a laptop with a USB-CAN
adapter. [`tools/README.md`](tools/README.md) says how to run it.
