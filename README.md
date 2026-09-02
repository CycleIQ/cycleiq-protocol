# CycleIQ Protocol

Shared C SDK for the CycleIQ ESC and display. It builds and parses
`cycleiq_frame_t` values; each platform sends those frames through its own CAN
driver.

Frames use classic CAN with extended IDs. The destination node is in bits 8..15
and the packet type is in bits 0..7. Multi-byte values are big-endian.

The display sends only these commands: gear up/down, support mode, ride mode,
walk, and sync request. The ESC sends only state, live speed/power, thermals,
and battery telemetry. Speed is centi-km/h and battery voltage is centivolts.
Power is signed watts.

`cycleiq_sync_request()` asks the ESC to immediately publish every telemetry
frame. The state frame is authoritative for applied gear, modes, and walk
state.

Run host tests with:

```sh
make -C tests run
```
