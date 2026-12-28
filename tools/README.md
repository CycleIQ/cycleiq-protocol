# Tools

Both need Python 3.10+ and the pinned packages:

```sh
python3 -m venv .venv && . .venv/bin/activate
pip install -r tools/requirements.txt
```

- [`regen.py`](regen.py) regenerates the files that come from the DBC
  ([`AGENTS.md`](../AGENTS.md)).
- [`bench.py`](bench.py) stands in for the display on the bench, below.

## bench.py: a display on a laptop

Drives an ESC that speaks protocol v1 through a USB-CAN adapter: it plays the
display's side of [`docs/spec.md`](../docs/spec.md), shows the telemetry and
logs every frame. It runs in a terminal on Linux or macOS, best at 120 x 35 or
larger; a smaller one cuts off the results at the bottom.

**It can turn the motor.** Secure the wheel first. The tool must be the only
display on the bus.

```sh
# socketcan: set the bitrate on the interface first
sudo ip link set can0 up type can bitrate 500000
python3 tools/bench.py --interface socketcan --channel can0

python3 tools/bench.py --interface slcan --channel /dev/ttyACM0
python3 tools/bench.py --interface pcan --channel PCAN_USBBUS1
```

It opens the bus at 500 kbit/s. `pcan` also needs PEAK's PCAN-Basic library.

### Keys

Heartbeats start with the tool, which wakes the ESC. Commands are refused until
the ESC has sent its info, or if its protocol major is different.

| Key | Does |
| --- | --- |
| up, down | gear up, gear down |
| `p`, `t`, `y` | set mode PAS, TORQUE, HYBRID (v1 ESCs answer `UNAVAILABLE`) |
| `n`, `m` | set ride mode Normal, Mountain (only within 5 s of the first heartbeat since the ESC's boot, before any gear, mode or Normal command) |
| `w`, held | walk |
| `s` | sync |
| `:` | type a config command: `read ID`, `write ID VALUE` or `describe ID`; Enter sends, Escape cancels |
| `h` | stop the heartbeat, to see HOLD and DEGRADED; again to restart it. After OFF: switch on again |
| `o` | OFF, sent three times; then the tool sends nothing until `h` |
| `q`, Ctrl-C | OFF, then quit |

- **Walk stops up to 0.15 s after you let go of `w`, or 0.7 s after a short
  tap.** A terminal doesn't report a key's release, only its repeats, so the
  tool stops when they stop. The ESC then takes up to 0.3 s more to drop walk.
  Key repeat must be on.
- Config values are raw integers in the parameter's own scale: with
  `decimals` 1, 25.0 is `250`. `describe` shows the scale and the range.
- `--` is a value that is stale, not available or not received yet.
- If the tool is killed, no OFF is sent: the ESC sees the heartbeat stop.

### Log

Each run writes `bench-<date>-<time>.log` (or `--log FILE`) with every frame
sent and received, other nodes' included, in candump's format. To replay it
through the DBC:

```sh
python3 -m cantools decode --single-line dbc/cycleiq.dbc < bench-20270101-120000.log
```
