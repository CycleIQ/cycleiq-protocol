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
include/cycleiq_protocol.h   public v1 API: IDs, enums, frame structs, builders, readers
include/cycleiq_link.h       public v1 behaviour helpers: freshness, liveness, ride commands, config
src/cycleiq_frames.c         builders and readers, over gen/
src/cycleiq_fresh.c          freshness (display) and liveness (ESC)
src/cycleiq_cmd.c            ride command sequencing (display) and duplicate detection (ESC)
src/cycleiq_cfg.c            config transactions (display) and their answers (ESC)
src/cycleiq_time.h           internal: elapsed time on a now_ms that wraps
tests/test_protocol.c        host tests of the frames (assert-based, no framework)
tests/test_link.c            host tests of freshness and liveness, on scripted timelines
tests/test_cmd.c             host tests of the ride command helpers, on scripted timelines
tests/test_cfg.c             host tests of the config helpers, on scripted timelines
tests/test_vectors.c         host test: runs the conformance vectors, as consumers' host tests do
tests/Makefile               builds and runs the host tests
tests/test_dbc.py            Python tests: the DBC against the agreed v1 values, the Python codec
tests/test_header.py         Python tests: the C header's enums and message numbers against the DBC
tests/test_vectors.py        Python tests: the vectors against the DBC, what the vectors cover
tests/test_display.py        Python tests: the display's behaviour (display.py) against docs/spec.md
tests/test_bench.py          Python tests: the bench tool against a fake ESC on a virtual bus
dbc/cycleiq.dbc              v1 frame layout: the source of truth
gen/cycleiq_dbc.{h,c}        v1 C codec generated from the DBC, used only by src/; never edit by hand
vectors/vectors.json         v1 conformance vectors: bytes and their decoded values, written by hand
vectors/cycleiq_vectors.{h,c}  the vectors in C and their runner, for host tests here and in consumers; generated, never edit by hand
tools/regen.py               checks the vectors, regenerates gen/, vectors/cycleiq_vectors.{h,c} and docs/protocol.md; --check fails if out of date
tools/vectors_c.py           renders vectors/cycleiq_vectors.{h,c}, for regen.py
tools/bench.py               stands in for the display on the bench, over a USB-CAN adapter
tools/README.md              how to run bench.py
tools/requirements.txt       pins cantools and python-can, which the Python tools and tests need
python/cycleiq_protocol/     v1 Python codec for tools and tests, over the DBC; the vector check (vectors.py); the display's side of the spec (display.py)
CMakeLists.txt               ESP-IDF component registration (used by peak)
cycleiq_protocol.mk          Make include (used by bldc)
.diffinitely.yml             AI reviewer settings
.github/diffinitely/         AI review guide, and what it adds for `safety` PRs
README.md                    purpose, CAN IDs, the API, how to consume, how to test
CHANGELOG.md                 wire changes per version (Keep a Changelog)
docs/compatibility.md        protocol version ↔ ESC ↔ display table
docs/protocol.md             v1 frame table generated from the DBC; never edit by hand
docs/spec.md                 protocol v1 specification: wire format and behaviour
docs/architecture.md         how the library is built: DBC, codegen, API, vectors, CI
```

## Build and test

There is nothing to build on its own; the tests compile the library: `src/*.c`
and `gen/*.c`, as `CMakeLists.txt` and `cycleiq_protocol.mk` do. `gen/` is not
on the include path, so `src/` includes its header by relative path.
`vectors/cycleiq_vectors.c` is only for host tests, so the consumer builds leave
it out.

```sh
make -C tests run
```

The Python tools and tests need Python 3.10+ and the pinned packages:

```sh
python3 -m venv .venv && . .venv/bin/activate
pip install -r tools/requirements.txt
python3 tools/regen.py            # after every edit of dbc/cycleiq.dbc or vectors/vectors.json
python3 tools/regen.py --check
python3 -m unittest discover -s tests -p 'test_*.py'
```

CI (CycleIQ/cycleiq-protocol#1) runs the same C tests with gcc and clang, with
sanitizers, and checks formatting (not of `gen/` and `vectors/`); a separate job
runs the Python commands above. To match the C jobs locally:

```sh
make -C tests clean run CC=gcc
make -C tests clean run CC=clang
make -C tests clean run \
  CFLAGS="-std=c11 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined"
clang-format --dry-run --Werror include/*.h src/*.[ch] tests/*.c
```

Use `clean` when switching compiler or flags: the Makefile only rebuilds when a
source changes. The format check needs the `.clang-format` added by #1
(clang-format 21.1.8 is what the cloud environment installs). Run
`make -C tests clean` before committing so the test binaries aren't left behind.

## Code style

- C11, 2-space indents, 80 columns, `clang-format` decides.
- Every public name starts with `cycleiq_` / `CYCLEIQ_`.
- Units go in names: `speed_ckph` (centi-km/h), `voltage_cv` (centivolts),
  `power_w`, `motor_c`.
- Builders return `false` on invalid input and never write a frame with an
  out-of-range value. Readers return `false` unless the exact ID, the length
  (8) and every value range are correct. Consumers rely on this to fail safe on
  bad data.
- No heap, no globals with state, no I/O.

## Rules

- **Wire changes need a `protocol-change` issue first**, approved by Dawid,
  before any code. A wire change is anything that changes bytes on the bus: a
  new frame, a new field, a changed ID, length, scale, range, enum value or
  byte order. Incompatible changes also get the `protocol-breaking` label.
- **Every frame change updates, in the same PR:**
  - `tests/test_protocol.c`: a round trip, and rejection of out-of-range
    values and malformed frames (wrong ID, wrong length)
  - `vectors/vectors.json`, and the generated files (`tools/regen.py`)
  - `CHANGELOG.md` under `## [Unreleased]` (Keep a Changelog)
- **Tag before consumers bump.** Consumers only pin tagged versions
  (`vMAJOR.MINOR.PATCH`). Creating a tag or release needs Dawid's approval:
  prepare the changelog entry and ask. Then bump `bldc` and `peak` in their
  own issues, and update `docs/compatibility.md`.
- Refactors that keep the wire identical need no `protocol-change` issue, but
  the tests must pass unchanged.
- **One issue, one PR, about 400 lines of feature code at most.** Feature
  code is the hand-written C in `include/` and `src/`. Tests, the DBC,
  generated files (`gen/`, `vectors/cycleiq_vectors.{h,c}`,
  `docs/protocol.md`), tooling (scripts, Makefiles, CI) and docs don't count.
  Each issue states its expected size; if the work heads past 400 lines, stop and propose a split in
  the issue before going on.
- Don't add CI workflows or labels by hand here; CI is owned by #1 and labels
  by `labels.yml` in `CycleIQ/.github`.

## Adding a frame

Only after the `protocol-change` issue is approved:

1. `dbc/cycleiq.dbc`: the message, its signals with their ranges, and any
   enums. Add its vectors to `vectors/vectors.json`, then run
   `tools/regen.py`. A new enum also goes in
   `python/cycleiq_protocol/__init__.py`.
2. `include/cycleiq_protocol.h`: the `CYCLEIQ_MSG_*` number, the
   `CYCLEIQ_ID_*`, the enum constants (open: `#define`; closed: a C enum), a
   struct with the DBC's signal names, and the builder and reader prototypes.
3. `src/cycleiq_frames.c`: a new ID goes in `cycleiq_msg_of()`. The builder
   checks pointers and ranges before it touches the frame, then calls
   `cycleiq_frame_start()` and the generated pack function. The reader checks
   pointers, then `cycleiq_frame_is()`, unpacks, and checks ranges before it
   writes the struct. Check every signal whose range is narrower than its type
   with the generated `*_is_in_range()`: the generated pack and unpack don't.
   Compare a C enum with its last value instead, before narrowing it. A signal
   with an NA value gets a `bool <field>_valid`, as in `cycleiq_live_t`; if
   its range includes the NA value, the builder has to refuse it itself, as in
   `cycleiq_build_tuning_log()`. A multiplexed message switches on its page
   and touches only that page's fields, as in `cycleiq_read_info()`; its page
   constants go in the header and in `tests/test_header.py`.
4. Tests and changelog, as above. `docs/spec.md`: when the frame is sent and
   what each side does with it.
5. The first wire addition since the last tag also raises the protocol minor:
   `CYCLEIQ_PROTOCOL_MINOR`, `PROTOCOL_MINOR` in
   `python/cycleiq_protocol/display.py` and `protocol` in
   `vectors/vectors.json`.
6. `make -C tests clean run`, plus the CI commands above.

## Protocol v1

The DBC file is the source of truth. `cantools` generates integer-only C from
it, behind a small hand-written library, and every consumer runs the same
conformance vectors
([ADR 0003](https://github.com/CycleIQ/.github/blob/main/docs/adr/0003-dbc-defined-protocol-with-generated-codecs.md),
[ADR 0012](https://github.com/CycleIQ/.github/blob/main/docs/adr/0012-protocol-v1-design.md)).

- Read [`docs/spec.md`](docs/spec.md) (what goes on the wire and how each side
  behaves) and [`docs/architecture.md`](docs/architecture.md) (how the library
  is built) before you change either.
- `dbc/cycleiq.dbc` wins over `docs/spec.md` for layout. An issue that needs a
  wire change the spec doesn't describe stops and asks.
- Which protocol version each consumer pins is in
  [`docs/compatibility.md`](docs/compatibility.md).

## AI review

[diffinitely](https://github.com/dkomeza/diffinitely), a GitHub App, reviews
every PR that isn't a draft or from a fork, and then every push to it. It reads
`.diffinitely.yml` and `.github/diffinitely/` from `main`, so a PR that changes
them is still reviewed by the old ones.

- If the issue is labelled `safety`, label the PR `safety` too: the review is
  then deeper, and `should-fix` findings also block approval.
- Fix each finding or answer it in its thread. A green `diffinitely` check only
  means that the review ran: read the verdict.
- When a rule here or in `docs/spec.md` changes, check that
  `.github/diffinitely/` still agrees.

## Done means

- The PR follows the org workflow (conventional-commit title, `Fixes` or
  `Refs`, Verify section with real output, HW test section).
- `make -C tests run` passes and its output is in the PR. CI is green once #1
  lands.
- README, changelog and this file are still accurate. Update `AGENTS.md` in
  any PR that changes layout, commands or rules.
