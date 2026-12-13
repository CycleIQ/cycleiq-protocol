# Compatibility

Which ESC (`bldc`) and display (`peak`) builds speak which protocol version.
Update this table whenever a protocol version is tagged or a consumer bumps
its submodule.

| Protocol | ESC (`CycleIQ/bldc`) | Display (`CycleIQ/peak`) | Notes |
| --- | --- | --- | --- |
| `0.1.0` | `master` from [`469d6d8`](https://github.com/CycleIQ/bldc/commit/469d6d85023b58dc8d040508e640d5c01eb0f576) (no tag yet) | `main` from [`37beedc`](https://github.com/CycleIQ/peak/commit/37beedccaf4ee27753f5e2837cc19d1cf92db429) | Both pin the untagged commit `a31c8f3`, which is wire-identical to `v0.1.0`. They move to the tag in CycleIQ/bldc#1 and CycleIQ/peak#14. |
| pre-0.1.0 (untagged) | [`v1.0.0`](https://github.com/CycleIQ/bldc/releases/tag/v1.0.0) | none on `main` | ESC `v1.0.0` pins protocol commit `53dd550`, an older, incompatible frame set (power on/off, config get/set, trip and protocol-version frames). It does **not** talk to a display built against `0.1.0`. |

A display and an ESC work together only when they share a protocol row.
