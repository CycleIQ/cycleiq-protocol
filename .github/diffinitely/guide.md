# cycleiq-protocol review guide

What to check in this repo, on top of the reviewer's built-in guide. This says
where to look; verify every claim against the checkout before you raise it.

## Ground rules

- Read `AGENTS.md`, and the parts of `docs/spec.md` and `docs/architecture.md`
  the PR touches. `dbc/cycleiq.dbc` is the truth for layout, `docs/spec.md` for
  behaviour. When the code and a doc disagree, say which one is wrong.
- `docs/architecture.md` also describes files that later issues add. A planned
  file that doesn't exist yet is not a finding.
- This library runs in the ESC and in the display. Ask what each side does with
  the change, including an older build on the other end of the bus.
- `gen/` is left out of the diff because CI regenerates and compares it. When
  the DBC, `tools/regen.py` or the cantools version changes, read the
  functions concerned in `gen/`.
- CI runs the host tests (gcc, clang, ASan, UBSan), `regen.py --check`, the
  Python tests and clang-format. Don't report what those would catch.

## Wire changes

A wire change is anything that changes bytes on the bus: an ID, a length, a
bit position, a scale, a range, an enum value, a new frame or field.

- It needs an approved `protocol-change` issue. A PR that changes the wire
  without naming one, or that doesn't say it changes the wire, is `blocking`.
- Check it is classed correctly by the spec's rules (Versions and
  compatibility): a new value in a closed enum, or a changed range or meaning,
  is a major change even though it looks like an addition.
- The DBC, the header, `src/`, `vectors/vectors.json`, the tests and
  `CHANGELOG.md` change together. Decode new vectors by hand against the DBC;
  a `reject` vector has exactly one fault.

## Frames (`src/cycleiq_frames.c`)

- A builder returns `false` on any out-of-range input and leaves the frame
  untouched. A reader returns `false` unless the ID, the length (8) and every
  value are valid, and then leaves the struct untouched. Breaking either is
  `blocking`: consumers rely on it to fail safe.
- The generated pack and unpack functions don't check ranges. Every signal
  whose range is narrower than its C type needs its own check.
- Closed enums: compare with the last value before narrowing or casting. Open
  enums and bit fields: unknown values must pass through, not be rejected.
- NA values: the reader clears `<field>_valid` and sets the field to 0. The
  builder refuses the NA value in a field marked valid, also where the DBC's
  range includes it (the tuning log).
- Multiplexed frames touch only their own page's fields and reject unknown
  pages.
- Reserved bits: written as 0, ignored when read.

## Behaviour helpers (`include/cycleiq_link.h`)

- Check every period, timeout, retry count and wrap rule against
  `docs/spec.md`, including the exact edge (stale *at* 300 ms, not after it).
- `now_ms` wraps. Compare differences, never absolute times, and make sure an
  expired state doesn't look fresh again after a wrap.
- Sequence numbers wrap differently: heartbeat and walk 255 → 0, commands
  255 → 1, config transactions 15 → 1. 0 has a special meaning in the last two.
- Think through restarts: the display restarts and the ESC doesn't, the ESC
  restarts and the display doesn't, and the first frame after each. Lost,
  repeated and late frames too.
- Only frames their reader accepts count as a sign of life.

## C

- No heap, I/O, blocking, floats or globals with state. Time is an argument.
- Integer promotion, sign mixing and narrowing, shifts of signed values, and
  `memcpy` lengths. It is compiled for 32-bit ARM and RISC-V as well as the
  64-bit host that runs the tests.
- Public names start with `cycleiq_` / `CYCLEIQ_`, carry their unit, and the
  headers stay usable from C++.
- A new source file outside `src/` or `gen/`, or a new include path, must work
  in both `CMakeLists.txt` and `cycleiq_protocol.mk`. CI builds neither.

## Python and tools

- `python/cycleiq_protocol/display.py` follows the same spec as the C helpers.
  When a PR changes behaviour in one, check whether the other still agrees.
- `tools/bench.py` drives a real ESC. Every way out of it must send OFF, and
  walk must stop on release.

## Tests

- New behaviour has tests that would fail without it: each range edge accepted
  and one past it rejected, NA, wrong ID, wrong length; for helpers, scripted
  timelines at the exact edge and across the wrap of `now_ms`.
- A refactor that claims to keep the wire identical leaves the existing tests
  and vectors unchanged.
