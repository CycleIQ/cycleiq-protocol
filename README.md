# CycleIQ Protocol

The CAN contract between the CycleIQ ESC ([`bldc`](https://github.com/CycleIQ/bldc))
and the Peak display ([`peak`](https://github.com/CycleIQ/peak)), as a small
C11 library. It builds and parses `cycleiq_frame_t` values; each device sends
and receives them through its own CAN driver. The library does no I/O and no
allocation.

Agents: read [`AGENTS.md`](AGENTS.md) before changing anything.

## Protocol v1

This is protocol v1. It is defined by:

- [`docs/protocol.md`](docs/protocol.md): the frame table, with every message's
  ID, period, signals and ranges. It is generated from
  [`dbc/cycleiq.dbc`](dbc/cycleiq.dbc), the source of truth for the layout.
- [`docs/spec.md`](docs/spec.md): how the ESC and the display behave: startup,
  heartbeat, commands, walk, stale data, config.
- [`docs/architecture.md`](docs/architecture.md): how this library is built.

Which ESC and display versions speak which protocol version is in
[`docs/compatibility.md`](docs/compatibility.md), and what changed between
versions in [`CHANGELOG.md`](CHANGELOG.md).

The version before it, v0.1.0, is incompatible with v1. Its frames and API are
in the README of
[its tag](https://github.com/CycleIQ/cycleiq-protocol/tree/v0.1.0).

### CAN IDs

The bus runs at 250 kbit/s. Every frame is classic CAN with a 29-bit extended ID
and 8 data bytes, little-endian. The ID says who **sends** the frame:

```
id = (priority << 24) | (0xC1 << 16) | (source node << 8) | message
```

| Node | Source |
| --- | --- |
| Display | `0x6A` |
| ESC | `0x6B` |

For example, the ESC's live telemetry (message `0x11`, priority 2) is
`0x02C16B11`. A lower priority number wins arbitration.

### The library

- [`cycleiq_protocol.h`](include/cycleiq_protocol.h) has the IDs and enums, and
  a struct, a builder and a reader for every message.
- [`cycleiq_link.h`](include/cycleiq_link.h) has the behaviour both sides must
  agree on. Its helpers send nothing and have no clock: you hand in the frames
  you receive and the time.

| Helper | Side | Does |
| --- | --- | --- |
| `cycleiq_fresh_t` | display | tells which telemetry is stale, and when the ESC is lost or restarted |
| `cycleiq_cmd_tx_t` | display | numbers, queues and resends ride commands |
| `cycleiq_cfg_client_t` | display | runs config transactions, from the request to the full answer or a timeout |
| `cycleiq_alive_t` | ESC | tells whether the display is alive, whether it asks for walk, and when to send info again |
| `cycleiq_cmd_rx_t` | ESC | makes sure that each ride command is applied once |
| `cycleiq_cfg_server_t` | ESC | makes sure that each config request is handled once, and repeats its answer for a resend |

## Using it

Add this repo as a git submodule (HTTPS URL), pinned to a release tag, then
include `cycleiq_protocol.h`.

### As an ESP-IDF component (CMake)

Put the submodule in your project's `components/` folder, named
`cycleiq_protocol`, so `CMakeLists.txt` registers it:

```sh
git submodule add https://github.com/CycleIQ/cycleiq-protocol.git \
  components/cycleiq_protocol
git -C components/cycleiq_protocol checkout v1.0.0
```

Then depend on it from the component that uses it:

```cmake
idf_component_register(SRCS "esc.c"
                       INCLUDE_DIRS "include"
                       REQUIRES cycleiq_protocol)
```

`peak` does this in `software/components/cycleiq_protocol`.

### As a Make include

`cycleiq_protocol.mk` appends the sources to `APPSRC` and the header folder to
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

/* Display: send a command. */
cycleiq_frame_t frame;
const cycleiq_command_t gear_up = {.seq = 1, .cmd = CYCLEIQ_COMMAND_GEAR_UP};
if (cycleiq_build_command(&frame, &gear_up)) {
  can_send_extended(frame.id, frame.data, frame.len);  /* your driver */
}

/* ESC: receive an extended-ID frame. */
cycleiq_command_t command;
if (cycleiq_frame_from_can(&frame, rx_id, rx_data, rx_len)) {
  switch (cycleiq_msg_of(frame.id)) {
  case CYCLEIQ_MSG_COMMAND:
    if (cycleiq_read_command(&frame, &command)) {
      /* use command.seq, command.cmd and command.arg */
    }
    break;
  default: /* another message, or CYCLEIQ_MSG_UNKNOWN */
    break;
  }
}
```

A builder returns `false` if a value is out of range. A reader returns `false`
unless the ID, the length and every value are valid. A field that can be "not
available", such as `speed_ckph`, has a `speed_ckph_valid` next to it: check it
before using the value. Counters, info and the tuning log send one page per
frame: check the page (`counter` or `page`) to know which fields were read.

### Checking it in your host tests

The conformance vectors are frames that every device must read and build the
same way. Run them in your own host tests, so that the library is checked with
your compiler and flags. Compile `vectors/cycleiq_vectors.c` together with
`src/*.c` and `gen/*.c`, with `include/` and `vectors/` on the include path:

```c
#include <stdio.h>

#include "cycleiq_vectors.h"

static void report(const char *name, const char *why) {
  printf("vector %s: %s\n", name, why);
}

int main(void) { return cycleiq_vectors_run(report) == 0 ? 0 : 1; }
```

`cycleiq_vectors_run()` returns the number of failing vectors, and the header
works from C++ too. The ESP-IDF component and the Make include leave this file
out, because firmware doesn't need it.

## Tests

Host tests need only a C compiler and `make`:

```sh
make -C tests run
```

`AGENTS.md` lists the extra compiler and sanitizer runs that CI does, and the
Python commands that check the DBC, the generated files and the conformance
vectors.

## Bench tool

`tools/bench.py` stands in for the display on a laptop with a USB-CAN
adapter. [`tools/README.md`](tools/README.md) says how to run it.
