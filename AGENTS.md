# AGENTS.md

Rules for agents working in `cycleiq-protocol`. `CLAUDE.md` is a symlink to
this file. The org-wide workflow (issues, labels, PRs, approvals) is in
[`CycleIQ/.github` CONTRIBUTING.md](https://github.com/CycleIQ/.github/blob/main/CONTRIBUTING.md);
this file adds what is specific to this repo.

## What this repo is

The CAN contract between the CycleIQ ESC and the Peak display, as a small C11
library. It builds and parses `cycleiq_frame_t` values; each consumer sends
and receives them through its own CAN driver. The library does no I/O, no
allocation and no blocking.

Consumers (both pin this repo as a git submodule):

| Consumer | Path in that repo | How it builds this repo |
| --- | --- | --- |
| [`bldc`](https://github.com/CycleIQ/bldc) (ESC, sends telemetry) | `external/cycleiq-protocol` | `include`s `cycleiq_protocol.mk` from `applications/cycleIQ/cycleIQ.mk` |
| [`peak`](https://github.com/CycleIQ/peak) (display, sends commands) | `software/components/cycleiq_protocol` | ESP-IDF component via `CMakeLists.txt` |

A change here does nothing to either device until the consumer bumps its
submodule, in its own issue and PR.

## Layout

```
include/cycleiq_protocol.h   public API: node IDs, packet types, lengths, builders, readers
src/cycleiq_protocol.c       the implementation
tests/test_protocol.c        host tests (assert-based, no framework)
tests/Makefile               builds and runs the host tests
CMakeLists.txt               ESP-IDF component registration (used by peak)
cycleiq_protocol.mk          Make include (used by bldc)
README.md                    purpose, frame table, how to consume, how to test
CHANGELOG.md                 wire changes per version (Keep a Changelog)
docs/compatibility.md        protocol version ↔ ESC ↔ display table
```

## Build and test

There is nothing to build on its own; the tests compile the library.

```sh
make -C tests run
```

CI (CycleIQ/cycleiq-protocol#1) runs the same tests with gcc and clang, with
sanitizers, and checks formatting. To match it locally:

```sh
make -C tests clean run CC=gcc
make -C tests clean run CC=clang
make -C tests clean run \
  CFLAGS="-std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined"
clang-format --dry-run --Werror include/*.h src/*.c tests/*.c
```

Use `clean` when switching compiler or flags: the Makefile only rebuilds when a
source changes. The format check needs the `.clang-format` added by #1
(clang-format 21.1.8 is what the cloud environment installs). Run
`make -C tests clean` before committing so the test binary isn't left behind.

## Code style

- C11, 2-space indents, 80 columns, `clang-format` decides.
- Every public name starts with `cycleiq_` / `CYCLEIQ_`.
- Units go in names: `speed_ckph` (centi-km/h), `voltage_cv` (centivolts),
  `power_w`, `motor_c`.
- Builders return `false` on invalid input and never write a frame with an
  out-of-range value. Readers return `false` unless the destination node,
  packet type, exact length and every value range are correct. Consumers rely
  on this to fail safe on bad data.
- No heap, no globals with state, no I/O.

## Rules

- **Wire changes need a `protocol-change` issue first**, approved by Dawid,
  before any code. A wire change is anything that changes bytes on the bus: a
  new frame, a new field, a changed ID, length, scale, range, enum value or
  byte order. Incompatible changes also get the `protocol-breaking` label.
- **Every frame change updates, in the same PR:**
  - `tests/test_protocol.c`: a round trip, and rejection of out-of-range
    values and malformed frames (wrong node, wrong length)
  - the frame table in `README.md`
  - `CHANGELOG.md` under `## [Unreleased]` (Keep a Changelog)
- **Tag before consumers bump.** Consumers only pin tagged versions
  (`vMAJOR.MINOR.PATCH`). Creating a tag or release needs Dawid's approval:
  prepare the changelog entry and ask. Then bump `bldc` and `peak` in their
  own issues, and update `docs/compatibility.md`.
- Refactors that keep the wire identical need no `protocol-change` issue, but
  the tests must pass unchanged.
- Don't add CI workflows or labels by hand here; CI is owned by #1 and labels
  by `labels.yml` in `CycleIQ/.github`.

## Adding a frame (current hand-written library)

Only after the `protocol-change` issue is approved:

1. `include/cycleiq_protocol.h`: add the packet type to `cycleiq_command_t`
   (display → ESC, sent to `CYCLEIQ_ESC_CAN_ID`) or `cycleiq_telemetry_t`
   (ESC → display, sent to `CYCLEIQ_DISPLAY_CAN_ID`), a `*_LEN` define, and
   builder and reader prototypes.
2. `src/cycleiq_protocol.c`: the builder calls `cycleiq_frame_init()` and
   `cycleiq_set_len()` then writes the payload; the reader checks pointers,
   then `cycleiq_is_command()` or `cycleiq_is_telemetry()`, then value ranges.
   Multi-byte values use `cycleiq_write_u16()` / `cycleiq_read_u16()`
   (big-endian).
3. Tests, README frame table and changelog, as above.
4. `make -C tests clean run`, plus the CI commands above.

## Protocol v1 is coming

Protocol v1 replaces the hand-written frames with a DBC file as the source of
truth, C and Python codecs generated by `cantools` (committed, CI checks they
are current), a markdown behaviour spec, and little-endian signals. See
[ADR-0003](https://github.com/CycleIQ/.github/blob/main/docs/adr/0003-dbc-defined-protocol-with-generated-codecs.md).
Don't start v1 work, or add a DBC, until its issue is `ready` and Dawid has
said go. Until then, keep the current library small and stable.

## Done means

- The PR follows the org workflow (conventional-commit title, `Fixes` or
  `Refs`, Verify section with real output, HW test section).
- `make -C tests run` passes and its output is in the PR. CI is green once #1
  lands.
- README, changelog and this file are still accurate. Update `AGENTS.md` in
  any PR that changes layout, commands or rules.
