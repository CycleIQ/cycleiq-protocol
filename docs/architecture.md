# CycleIQ protocol v1: library architecture

How protocol v1 is built in this repo: the DBC, the code generated from it,
the hand-written C library around that code, the conformance vectors and CI,
and how `bldc` and `peak` consume it. What goes on the wire and how each side
behaves is in [`spec.md`](spec.md). Agreed with Dawid on 2026-12-15
([ADR 0012](https://github.com/CycleIQ/.github/blob/main/docs/adr/0012-protocol-v1-design.md),
which amends [ADR 0003](https://github.com/CycleIQ/.github/blob/main/docs/adr/0003-dbc-defined-protocol-with-generated-codecs.md)).

**Status: partly built.** The repo has v1's DBC, `gen/`, `docs/protocol.md`,
Python codec and conformance vectors, the frame API for every v1 message, and
the behaviour helpers. The issues that build the rest are grouped
under the protocol v1 epics in this repo.

## Principles

- **One source of truth per concern.** The DBC for layout; `spec.md` for
  behaviour; `vectors/vectors.json` for bytes that every consumer must agree
  on. Everything else is generated from them or tested against them.
- **Consumers never touch generated code.** `cantools`' C output is an
  implementation detail behind a small hand-written API. Its unpack functions
  check only that a buffer is long enough and never check ranges, so on their
  own they can't give the guarantee consumers rely on (below).
- **Readers fail closed.** A reader returns `false` unless the ID is exactly
  the message's, the DLC is 8, every closed-enum value is known, and every
  value is in range or the field's NA value. Builders return `false` on
  out-of-range input and never write such a frame.
- **Pure C11, as today.** No heap, no I/O, no globals with state, no blocking,
  no floats. Time is an argument (`now_ms`). Every function takes its state by
  pointer, so tests and consumers can run several instances.
- **Integer units in names**, as on the wire: `speed_ckph`, `current_da`,
  `voltage_cv`, `torque_dnm`, `energy_mwh`. Consumers convert at their own
  boundary (`bldc`'s `link` to float SI; the display's vehicle model to its
  unit types).

## Layout

```
dbc/cycleiq.dbc                  frame layout: the source of truth
gen/cycleiq_dbc.{h,c}            cantools C output, committed, internal
include/cycleiq_protocol.h       public: IDs, enums, frame structs, builders, readers
include/cycleiq_link.h           public: behaviour helpers (freshness, commands, config)
src/cycleiq_frames.c             builders and readers, over gen/
src/cycleiq_fresh.c              freshness and liveness
src/cycleiq_cmd.c                ride command sequencing
src/cycleiq_time.h               internal: elapsed time on a now_ms that wraps
src/cycleiq_cfg.c                config transactions
vectors/vectors.json             conformance vectors: the source
vectors/cycleiq_vectors.{h,c}    generated C tables and runner, committed
python/cycleiq_protocol/         Python codec: the DBC through cantools, enums, NA
tools/regen.py                   regenerates gen/, vectors/*.c|h and docs/protocol.md; --check
tools/vectors_c.py               renders vectors/*.c|h, for regen.py
tools/bench.py                   stands in for the display on the bench (tools/README.md)
tools/requirements.txt           cantools==45.3.1 (pinned: its output differs between versions), python-can
tests/                           C host tests (as today) and Python tests
docs/spec.md                     behaviour spec (this design)
docs/architecture.md             this file
docs/protocol.md                 frame table generated from the DBC
docs/compatibility.md            protocol ↔ ESC ↔ display versions
CMakeLists.txt, cycleiq_protocol.mk   consumer builds: src/ and gen/
```

Which issue adds which file is in the v1 epics; the files that exist so far
are in [`AGENTS.md`](../AGENTS.md).

## The DBC and generated code

- `dbc/cycleiq.dbc` has one `BO_` per message from [`protocol.md`](protocol.md),
  with extended IDs, DLC 8, little-endian (`@1`) signals, scale 1 and offset 0
  (the integer units are in the signal names), a range on every signal,
  `VAL_` tables for the enums and NA values, `VAL_TABLE_` tables that name the
  bits of the bit fields, and `SG_ ... M` / `mN` multiplexing for
  counters, info, the config frames and the tuning log. Transmitter nodes are
  `DISPLAY` and `ESC`.
- `tools/regen.py` runs
  `cantools generate_c_source --no-floating-point-numbers --database-name cycleiq_dbc`
  into `gen/`, and drops the generation time and the
  `*_is_in_phys_range(double)` helpers, which cantools emits despite that
  flag. The result is integer-only, allocates nothing, and compiles
  with `-std=c11 -Wall -Wextra -Werror -pedantic` (checked on a draft of the
  v1 frames with cantools 45.3.1).
- Generated files are committed so consumers build without Python. CI runs
  `tools/regen.py --check`, which fails if any generated file differs.
- `gen/` is compiled into the library but its header is not on the
  consumers' include path. Only `src/` includes it.

## Frame API (`cycleiq_protocol.h`)

The frame type stays as in v0.1.0, so consumers' CAN drivers don't change:

```c
typedef struct {
  uint32_t id;
  uint8_t len;
  uint8_t data[8];
} cycleiq_frame_t;
```

Around it:

- **IDs:** `CYCLEIQ_ID(prio, node, msg)`, the node and message constants, one
  `CYCLEIQ_ID_<MESSAGE>` per message, and `cycleiq_msg_of(id)`, which maps an
  ID to a `cycleiq_msg_t` (or `CYCLEIQ_MSG_UNKNOWN` for anything outside the
  `0xC1` block or not yet assigned). Consumers dispatch on it.
- **Enums** from [spec: enums](spec.md#enums), with fixed values. Open enums
  are stored as `uint8_t` with named constants, so an unknown value from a
  newer minor version passes through; closed enums are C enums.
- **One struct per message**, fields named as the DBC signals. Fields with an
  NA value have a `bool <field>_valid` next to them; the reader sets it, the
  builder writes the NA value when it is false. The reader sets a field that is
  NA to 0.
- **One builder and one reader per message:**

  ```c
  bool cycleiq_build_live(cycleiq_frame_t *frame, const cycleiq_live_t *live);
  bool cycleiq_read_live(const cycleiq_frame_t *frame, cycleiq_live_t *live);
  ```

  Multiplexed messages take the page in the struct (`counter`, `page`, `op`)
  and fill only that page's fields. A reader leaves the other pages' fields as
  they were, so one struct can collect all of info, and returns `false` for a
  page it doesn't know: the caller ignores it like an unknown message.
- `cycleiq_frame_from_can()` keeps v0.1.0's role: it copies a driver's
  `(id, data, len)` into a frame, rejecting `len > 8`.

The v0.1.0 builders, readers, node constants and `(destination << 8) | type`
ID macros are removed in the same change that adds the v1 API (`feat!`).
Consumers move from one to the other when they bump the submodule.

## Behaviour helpers (`cycleiq_link.h`)

Pure state machines that encode the timing in `spec.md`, so the ESC and both
display firmwares don't each reimplement it. Each is a struct the caller owns
plus functions that take `now_ms`; none sends anything. The caller hands
frames in and gets frames to send out.

`cycleiq_fresh_t` and `cycleiq_alive_t` take every received frame and run the
readers themselves, so a frame that a reader rejects never counts as a sign of
life. Stale times come from the DBC's periods. Expiry is recorded, not only
computed, so nothing looks fresh again when `now_ms` wraps around.

| Helper | Side | Does |
| --- | --- | --- |
| `cycleiq_fresh_t` | display | per-message last-receive time; `cycleiq_fresh_ok()` against the spec's stale times, `cycleiq_fresh_page_ok()` for one page of counters or info; `cycleiq_esc_lost()` after 1 s of silence; boot-id change detection |
| `cycleiq_alive_t` | ESC | heartbeat liveness: alive only on a matching major and a changed `seq`; `cycleiq_alive_stale()` after 300 ms; `cycleiq_alive_take_info_due()`, the boot-id mismatch timer that triggers re-sending info. The same counter check, with 300 ms, for walk (`cycleiq_alive_walk_requested()`). |
| `cycleiq_cmd_tx_t` | display | command numbering, a queue of 4, one in flight, resend every 100 ms up to 5 times, completion on the echo in state, the result or a timeout reported to the caller; `cycleiq_cmd_tx_reset()` drops everything when the ESC is lost, but numbering goes on |
| `cycleiq_cmd_rx_t` | ESC | duplicate detection on `seq`; the caller applies new commands and reports the result, which the helper keeps for the next state frame; a number is echoed only once it has its result |
| `cycleiq_cfg_client_t` | display | one transaction in flight, `txn` numbering, 200 ms retry up to 3 times, assembling the three `DESCRIBE` responses, unsolicited `STORE_FAILED`; `cycleiq_cfg_client_reset()` drops the transaction when the ESC is lost, but numbering goes on |
| `cycleiq_cfg_server_t` | ESC | duplicate detection with the cached response; the caller does the actual read, validate and stage (CycleIQ/bldc#57, #66) and hands the result back with its request, so a late one is refused; response frames are given out one at a time, for the ESC's frame budget |

The ESC's own decisions stay in `bldc`: what HOLD and DEGRADED do, the
Mountain window, which modes are available, the telemetry scheduler and its
two-frames-per-tick budget. The protocol fixes only the timing both sides
must agree on.

## Conformance vectors

Bytes that every consumer must decode the same way, checked in three places.

### Source

`vectors/vectors.json`, hand-written:

```json
{
  "protocol": "1.0.0",
  "vectors": [
    {
      "name": "live_typical",
      "id": "0x02C16B11",
      "data": "e2 09 2c 01 7b 00 c8 00",
      "expect": "accept",
      "fields": { "speed_ckph": 2530, "power_w": 300,
                  "battery_current_da": 123, "motor_current_da": 200 }
    },
    {
      "name": "live_speed_na",
      "id": "0x02C16B11",
      "data": "ff ff 00 00 00 00 00 00",
      "expect": "accept",
      "fields": { "speed_ckph": null, "power_w": 0,
                  "battery_current_da": 0, "motor_current_da": 0 }
    },
    {
      "name": "state_ride_mode_unknown",
      "id": "0x01C16B10",
      "data": "02 42 00 00 00 00 07 01",
      "expect": "reject"
    }
  ]
}
```

- Every message and every page has at least one `accept` vector with
  non-trivial values in every field, and vectors for its NA values.
- `reject` vectors cover each class: wrong DLC, an ID one bit off, a value
  out of range, an unknown closed-enum value. Each has one fault only, and
  every signal that has invalid values has one. No reader may accept them,
  whichever message it is for. Reserved bits set to 1 are an `accept` vector
  (readers ignore them).
- `null` is the NA value.
- `tests/test_vectors.py` checks this coverage, so a new message, page or
  range needs its vectors in the same PR.

### Checked against the DBC (Python)

`tools/regen.py` (and `--check`) loads the DBC with cantools and fails if any
`accept` vector doesn't round-trip (`decode(data) == fields` and
`encode(fields) == data` with its reserved bits cleared, NA as its raw value),
or if the DBC accepts a `reject` vector. This catches a vector that disagrees
with the DBC before any C runs. The check is in
`python/cycleiq_protocol/vectors.py`; the Python tests run it too.

### Run against the C library, in every repo

`tools/regen.py` turns the JSON into `vectors/cycleiq_vectors.c`: one table
per message with the expected structs, and a runner:

```c
/* Returns the number of failing vectors; calls report() once for each. */
int cycleiq_vectors_run(void (*report)(const char *name, const char *why));
```

For each vector, the runner calls the public reader (`accept`: returns true
and fills exactly the expected struct; `reject`: every reader returns false)
and, for `accept`, the builder (the expected struct builds exactly `data`,
reserved bits 0). On a multiplexed message, "exactly" includes leaving the
other pages' fields as they were. `report()` gets the first thing that is wrong
with a vector.

A consumer adds it to its host tests, not to its firmware:

- compile `vectors/cycleiq_vectors.c` with the library's `src/*.c` and
  `gen/*.c`, with `include/` on the include path. `cycleiq_protocol.mk` and
  `CMakeLists.txt` leave it out, since they build the firmware;
- include `vectors/cycleiq_vectors.h`, call `cycleiq_vectors_run()`, and fail
  the test if it doesn't return 0.

[`tests/test_vectors.c`](../tests/test_vectors.c) is a complete example.

- This repo's host tests call it with gcc and clang, with sanitizers.
- `bldc` compiles `vectors/cycleiq_vectors.c` into its host tests and calls
  it (CycleIQ/bldc#59).
- `peak`'s host tests do the same from C++ (the header has `extern "C"`),
  when the display adopts v1.

So the same bytes are checked with each consumer's own compiler and flags.

## Python codec

`python/cycleiq_protocol/` is not generated code: cantools has no Python code
generator. It loads `dbc/cycleiq.dbc` with cantools at run time, takes the
enums and NA values from it, and encodes and decodes by message name. Its
users are `tools/regen.py` (vector checks, the docs table), the Python tests,
and capture or bench tools. The Python tests check each enum against the spec's
values and against the C header's constants (`tests/test_header.py`).

`python/cycleiq_protocol/display.py` is the display's side of `spec.md` in
Python: heartbeat, sync, commands, walk, config, OFF and staleness, with time
as an argument and no I/O. `tools/bench.py` puts a bus, a log and a keyboard
around it to drive an ESC on the bench before a v1 display exists. It is a
bench stand-in, not a reference: when it disagrees with the spec, the spec
wins.

## Generated docs

`tools/regen.py` also writes [`docs/protocol.md`](protocol.md): one table per
message (ID, priority, sender, period from a DBC attribute, signals with bits,
type, unit, range, NA and enum values, and the DBC's comments), and the bit
names. `--check` covers it. The spec and the README link to it.

## CI

On top of today's jobs (gcc and clang host tests, sanitizers, clang-format
21.1.8, PR title):

| Job | Runs |
| --- | --- |
| Generated files current | `pip install -r tools/requirements.txt` then `python3 tools/regen.py --check` |
| Python tests | `python3 -m unittest discover -s tests -p 'test_*.py'` |
| C host tests | as today; now also the conformance runner |

Generated files (`gen/`, `vectors/cycleiq_vectors.{h,c}`) are excluded from
the clang-format check.

## Consumers

| | `bldc` (ESC) | `peak` (display) |
| --- | --- | --- |
| Pins | the v1 tag at `external/cycleiq-protocol` (CycleIQ/bldc#59) | the v1 tag at `software/components/cycleiq_protocol`, in the Track 4 rewrite |
| Builds | `cycleiq_protocol.mk` adds `src/*.c` and `gen/*.c` to `APPSRC` | `CMakeLists.txt` registers `src/*.c` and `gen/*.c` |
| Frames | `link` dispatches on `cycleiq_msg_of()`, reads with the readers, converts to float SI | the CycleIQ backend reads into the vehicle model |
| Helpers | `cycleiq_alive_t`, `cycleiq_cmd_rx_t`, `cycleiq_cfg_server_t` | `cycleiq_fresh_t`, `cycleiq_cmd_tx_t`, `cycleiq_cfg_client_t` |
| Vectors | host tests call `cycleiq_vectors_run()` | host tests call `cycleiq_vectors_run()` |

The display's current C firmware stays on v0.1.0; the rewrite (Track 4,
ADR 0004) is the first display to speak v1 (ADR 0012). Until then, a v1 ESC
never sees a heartbeat and never gives assist.

## Testing in this repo

| Layer | What |
| --- | --- |
| Builders and readers | round trip per message and page; every range edge accepted and one past it rejected; NA; wrong DLC; wrong ID; reserved bits ignored |
| Helpers | scripted timelines with `now_ms`: stale at exactly three periods, ESC lost at 1 s, a repeated heartbeat `seq` not alive, a resent command not applied twice, give-up after 5 resends, config retry and duplicate detection |
| Vectors | the runner, with gcc and clang, with sanitizers |
| Python | the DBC loads; enums match; vectors agree with the DBC and cover every message, page, NA value and range |
