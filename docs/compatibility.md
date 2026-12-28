# Compatibility

Which ESC (`bldc`) and display (`peak`) builds speak which protocol version.
Update this table whenever a protocol version is tagged or a consumer bumps
its submodule.

| Protocol | ESC (`CycleIQ/bldc`) | Display (`CycleIQ/peak`) | Notes |
| --- | --- | --- | --- |
| [`v1.0.0`](https://github.com/CycleIQ/cycleiq-protocol/releases/tag/v1.0.0) | none yet; comes with CycleIQ/bldc#59 | none yet; comes with the display rewrite | Incompatible with `v0.1.0`: a v1 ESC gives no assist to a v0.1.0 display, and a v1 display sends no ride commands to a v0.1.0 ESC. The bus runs at 250 kbit/s, against 500 with `v0.1.0`; at different bit rates the two can't communicate at all. |
| [`v0.1.0`](https://github.com/CycleIQ/cycleiq-protocol/releases/tag/v0.1.0) | `master` from [`e71d0d8`](https://github.com/CycleIQ/bldc/commit/e71d0d8cd3cff4e35d76cc9a93299b0931986606) (CycleIQ/bldc#8); tag [`v0.0.1`](https://github.com/CycleIQ/bldc/releases/tag/v0.0.1) | `main` from [`1b2fbcb`](https://github.com/CycleIQ/peak/commit/1b2fbcb8211f811573cbb5c48889507577f36f07) (CycleIQ/peak#30); no display tag yet | Both pin the tag `v0.1.0` (`c1e0197`). Earlier `bldc` `master` (from `469d6d8`) and `peak` `main` (from `37beedc`) pinned the untagged commit `a31c8f3`, which is wire-identical. `bldc` `master` is based on VESC 7.00 since CycleIQ/bldc#14; the protocol does not depend on the VESC version. |
| pre-0.1.0 (untagged) | `v1.0.0` (tag since removed) | none on `main` | ESC `v1.0.0` (VESC 6.05 base) pins protocol commit `53dd550`, an older, incompatible frame set (power on/off, config get/set, trip and protocol-version frames). It does **not** talk to a display built against `0.1.0`. |

A display and an ESC work together only when they share a protocol row.
