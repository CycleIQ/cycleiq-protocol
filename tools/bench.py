#!/usr/bin/env python3
"""Stand in for the display on the bench: drive an ESC over protocol v1.

    python3 tools/bench.py --interface socketcan --channel can0

Sends heartbeats from the start, so it wakes the ESC. Shows the telemetry,
sends commands from the keyboard and logs every frame. See tools/README.md.

Needs tools/requirements.txt, and a terminal on Linux or macOS.
"""

import argparse
import curses
import sys
import time
from collections import deque
from collections.abc import Callable, Mapping
from decimal import Decimal
from enum import IntEnum
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "python"))

import can  # noqa: E402
import cycleiq_protocol as protocol  # noqa: E402
from cantools.database import EncodeError  # noqa: E402
from cycleiq_protocol import (  # noqa: E402
    AssistMode,
    Command,
    ConfigRequestOp,
    ConfigStatus,
    RideMode,
)
from cycleiq_protocol.display import (  # noqa: E402
    PROTOCOL_MAJOR,
    PROTOCOL_MINOR,
    BadFrame,
    CommandAnswered,
    CommandFailed,
    ConfigAnswered,
    ConfigFailed,
    Display,
    EscLost,
    Event,
    NewBootId,
    Power,
    Refused,
    RideCommand,
    StoreFailed,
)

BITRATE = 500_000

RECEIVE_WAIT_S = 0.005
REDRAW_PERIOD_MS = 100

# A terminal reports a held key as repeats and never reports its release. The
# first repeat takes up to about 660 ms; after that they are close together.
WALK_FIRST_REPEAT_MS = 700
WALK_NEXT_REPEAT_MS = 150

SHOWN_MESSAGES = (
    "STATE",
    "LIVE",
    "RIDER",
    "BATTERY",
    "THERMALS",
    "COUNTERS",
    "INFO",
)

KEY_COMMANDS = {
    "KEY_UP": (Command.GEAR_UP, 0),
    "KEY_DOWN": (Command.GEAR_DOWN, 0),
    "p": (Command.SET_MODE, AssistMode.PAS),
    "t": (Command.SET_MODE, AssistMode.TORQUE),
    "y": (Command.SET_MODE, AssistMode.HYBRID),
    "n": (Command.SET_RIDE_MODE, RideMode.NORMAL),
    "m": (Command.SET_RIDE_MODE, RideMode.MOUNTAIN),
    "s": (Command.SYNC, 0),
}

HELP = (
    "up/down gear | p PAS | t TORQUE | y HYBRID | n Normal | m Mountain | s sync",
    "hold w walk | h heartbeat stop/start, or switch on | o OFF | q OFF and quit",
    ": config: read ID, write ID VALUE (raw), describe ID",
)

CONFIG_USAGE = "config: read ID, write ID VALUE or describe ID"

FLAG_NAMES = {
    ("STATE", "faults"): protocol.Fault,
    ("INFO", "capabilities"): protocol.Capability,
    ("CONFIG_RESPONSE", "flags"): protocol.ConfigFlag,
}


class Bench:
    """One session: the display's logic, on a bus, a log and a keyboard."""

    def __init__(
        self,
        bus: can.BusABC,
        log: can.Listener,
        clock_ms: Callable[[], int] = lambda: time.monotonic_ns() // 1_000_000,
    ):
        # What happened, oldest first, and how many times in a row.
        self.notes: deque[tuple[str, int]] = deque(maxlen=100)
        # The config command being typed, or None.
        self.prompt: str | None = None
        self.display = Display(report=lambda event: self._note(describe(event)))
        self._bus = bus
        self._log = log
        self._clock_ms = clock_ms
        self._walk_until_ms = 0
        self._quitting = False

    @property
    def finished(self) -> bool:
        return self._quitting and self.display.power is Power.OFF

    def step(self, wait_s: float = 0) -> None:
        """Send what is due, then take in at most one frame."""
        now_ms = self._clock_ms()
        if now_ms >= self._walk_until_ms:
            self.display.stop_walk()
        for frame in self.display.poll(now_ms):
            self._send(
                can.Message(
                    arbitration_id=frame.frame_id,
                    is_extended_id=True,
                    data=frame.data,
                    is_rx=False,
                )
            )

        message = self._bus.recv(wait_s)
        if message is None:
            return
        self._write_log(message)
        if not message.is_error_frame and not message.is_remote_frame:
            self.display.receive(
                message.arbitration_id, bytes(message.data), self._clock_ms()
            )

    def quit(self) -> None:
        """Finish once the ESC has been sent OFF."""
        self._quitting = True
        if self.display.power is Power.ON:
            self.display.switch_off()

    def press(self, key: str) -> None:
        """Handle a key, named as curses' getkey() does."""
        try:
            if self.prompt is None:
                self._press_command_key(key)
            else:
                self._press_prompt_key(key)
        except (Refused, EncodeError) as why:
            self._note(f"refused: {why}")

    def _press_command_key(self, key: str) -> None:
        if key in KEY_COMMANDS:
            self.display.command(*KEY_COMMANDS[key])
        elif key == "w":
            self._hold_walk()
        elif key == "h":
            self._toggle_heartbeat()
        elif key == "o":
            self.display.switch_off()
        elif key == "q":
            self.quit()
        elif key == ":":
            self.prompt = ""

    def _press_prompt_key(self, key: str) -> None:
        if key in ("\n", "\r", "KEY_ENTER"):
            line, self.prompt = self.prompt, None
            self.display.request_config(*parse_config(line))
        elif key == "\x1b":
            self.prompt = None
        elif key in ("KEY_BACKSPACE", "\x7f", "\b"):
            self.prompt = self.prompt[:-1]
        elif len(key) == 1 and key.isprintable():
            self.prompt += key

    def _hold_walk(self) -> None:
        is_repeat = self.display.walking
        self.display.start_walk()
        self._walk_until_ms = self._clock_ms() + (
            WALK_NEXT_REPEAT_MS if is_repeat else WALK_FIRST_REPEAT_MS
        )

    def _toggle_heartbeat(self) -> None:
        if self.display.power is Power.ON:
            self.display.heartbeat_running = not self.display.heartbeat_running
        else:
            self.display.switch_on()

    def _send(self, message: can.Message) -> None:
        try:
            self._bus.send(message)
        except can.CanOperationError as error:
            # Normal while nothing on the bus acknowledges: the ESC is unpowered.
            self._note(f"not sent: {error}")
        else:
            self._write_log(message)

    def _write_log(self, message: can.Message) -> None:
        # One clock for both directions: adapters stamp only what they receive,
        # some with a clock of their own.
        message.timestamp = time.time()
        self._log.on_message_received(message)

    def _note(self, text: str) -> None:
        count = 1
        if self.notes and self.notes[-1][0] == text:
            _, count = self.notes.pop()
            count += 1
        self.notes.append((text, count))

    # What is on screen

    def render(self, width: int) -> list[str]:
        display = self.display
        heartbeat = display.power is Power.ON and display.heartbeat_running
        lines = [
            f"display v{PROTOCOL_MAJOR}.{PROTOCOL_MINOR} {display.power.value}"
            f" | heartbeat {'running' if heartbeat else 'STOPPED'}"
            f" | walk {'HELD' if display.walking else 'released'}"
            f" | {self._esc_status()}",
            "",
            *HELP,
            "" if self.prompt is None else f"config> {self.prompt}_",
        ]
        now_ms = self._clock_ms()
        for message_name in SHOWN_MESSAGES:
            fields = display.telemetry(message_name, now_ms)
            lines += _grid(
                message_name.lower(), field_cells(message_name, fields), width
            )
        notes = [
            text if count == 1 else f"{text} (x{count})" for text, count in self.notes
        ]
        return [*lines, "", *reversed(notes)]

    def _esc_status(self) -> str:
        major = self.display.esc_major()
        if major is None:
            return "ESC: no info"
        if major != PROTOCOL_MAJOR:
            return f"UPDATE REQUIRED: the ESC speaks v{major}"
        return f"ESC boot id {self.display.boot_id}"


def parse_config(line: str) -> tuple[ConfigRequestOp, int, int | None]:
    try:
        match line.split():
            case ["read", param_id]:
                return ConfigRequestOp.READ, int(param_id), None
            case ["write", param_id, value]:
                return ConfigRequestOp.WRITE, int(param_id), int(value)
            case ["describe", param_id]:
                return ConfigRequestOp.DESCRIBE, int(param_id), None
    except ValueError:
        pass
    raise Refused(CONFIG_USAGE)


def describe(event: Event) -> str:
    match event:
        case CommandAnswered(command, result):
            result_name = _enum_name(protocol.CommandResult, result)
            return f"{_command_text(command)}: {result_name}"
        case CommandFailed(command, why):
            return f"{_command_text(command)}: {why.value}"
        case ConfigAnswered(request, response):
            return f"{_config_text(request)}: {_config_response_text(response)}"
        case ConfigFailed(request, why):
            return f"{_config_text(request)}: {why.value}"
        case StoreFailed(param_id):
            return f"config {param_id}: STORE_FAILED, the change wasn't saved"
        case NewBootId(boot_id):
            return f"new ESC boot id {boot_id}"
        case EscLost():
            return "ESC lost: no frames for 1 s"
        case BadFrame(message, why):
            return f"bad {message} frame: {why}"
    raise TypeError(event)


def _command_text(command: RideCommand) -> str:
    match command.command:
        case Command.SET_MODE:
            arg = " " + _enum_name(AssistMode, command.arg)
        case Command.SET_RIDE_MODE:
            arg = " " + _enum_name(RideMode, command.arg)
        case _:
            arg = ""
    return f"command {command.seq} {command.command.name}{arg}"


def _config_text(request: Mapping[str, int]) -> str:
    text = f"config {request['op'].name.lower()} {request['param_id']}"
    return f"{text} {request['value']}" if "value" in request else text


def _config_response_text(response: Mapping[str, int | None]) -> str:
    header = ("op", "txn", "param_id", "status")
    values = {name: raw for name, raw in response.items() if name not in header}
    if "write_value" not in values and response["status"] != ConfigStatus.OK:
        # Only a failed write still answers with a value: the one in force.
        values = {}
    return ", ".join(
        [_enum_name(ConfigStatus, response["status"])]
        + [
            f"{name} {format_value('CONFIG_RESPONSE', name, raw)}"
            for name, raw in values.items()
        ]
    )


def field_cells(message_name: str, fields: Mapping[str, int | None]) -> list[str]:
    """'name value' for each signal of a message, with -- where there is none."""
    message = protocol.DATABASE.get_message_by_name(message_name)
    cells = []
    by_page = sorted(message.signals, key=lambda signal: signal.multiplexer_ids or [])
    for signal in by_page:
        if signal.is_multiplexer:
            continue
        # The value is shown in the DBC's unit, not in the one in the name.
        name = signal.name.rsplit("_", 1)[0] if signal.unit else signal.name
        raw = fields.get(signal.name)
        value = "--" if raw is None else format_value(message_name, signal.name, raw)
        cells.append(f"{name} {value}")
    return cells


def format_value(message_name: str, signal_name: str, raw: int) -> str:
    if flags := FLAG_NAMES.get((message_name, signal_name)):
        return _bit_names(raw, {flag.value: flag.name for flag in flags})
    if signal_name == "modes_available":
        return _bit_names(raw, {1 << mode: mode.name for mode in AssistMode})
    message = protocol.DATABASE.get_message_by_name(message_name)
    signal = message.get_signal_by_name(signal_name)
    if signal.choices and raw in signal.choices:
        return str(signal.choices[raw])
    if not signal.unit:
        return str(raw)
    # A unit is "W", or with a step, "0.1 A".
    step, _, unit = signal.unit.rpartition(" ")
    return f"{raw * Decimal(step or 1)} {unit}"


def _bit_names(raw: int, names: Mapping[int, str]) -> str:
    bits = [1 << n for n in range(raw.bit_length()) if raw & 1 << n]
    return "+".join(names.get(bit, f"{bit:#x}") for bit in bits) or "none"


def _enum_name(enum: type[IntEnum], raw: int) -> str:
    return enum(raw).name if raw in enum.__members__.values() else str(raw)


def _grid(title: str, cells: list[str], width: int) -> list[str]:
    """Lay out cells in columns under a title; a long cell takes several."""
    indent, column = 10, 27
    lines = [title.ljust(indent)]
    for cell in cells:
        columns = len(cell) // column + 1
        cell = cell.ljust(columns * column)
        if len(lines[-1]) > indent and len(lines[-1]) + len(cell) > width:
            lines.append(" " * indent)
        lines[-1] += cell
    return lines


def run(bench: Bench, screen: curses.window) -> None:
    curses.curs_set(0)
    screen.nodelay(True)
    next_redraw_s = 0.0
    while not bench.finished:
        try:
            while key := _read_key(screen):
                bench.press(key)
            bench.step(RECEIVE_WAIT_S)
        except KeyboardInterrupt:
            bench.quit()
        if time.monotonic() >= next_redraw_s:
            next_redraw_s = time.monotonic() + REDRAW_PERIOD_MS / 1000
            _draw(bench, screen)


def _read_key(screen: curses.window) -> str | None:
    try:
        return screen.getkey()
    except curses.error:
        return None


def _draw(bench: Bench, screen: curses.window) -> None:
    height, width = screen.getmaxyx()
    screen.erase()
    # One column short: writing the last cell of the screen is an error.
    for row, line in enumerate(bench.render(width - 1)[:height]):
        screen.addnstr(row, 0, line, width - 1)
    screen.refresh()


def main() -> int:
    parser = argparse.ArgumentParser(
        description=__doc__.splitlines()[0],
        epilog="Keys: " + " | ".join(HELP),
    )
    parser.add_argument(
        "--interface",
        required=True,
        help="python-can interface: socketcan, slcan, pcan, virtual, ...",
    )
    parser.add_argument(
        "--channel", help="its channel: can0, /dev/ttyACM0, PCAN_USBBUS1, ..."
    )
    parser.add_argument(
        "--log",
        type=Path,
        default=Path(time.strftime("bench-%Y%m%d-%H%M%S.log")),
        help="log file to create, in candump's format (default: %(default)s)",
    )
    args = parser.parse_args()
    if args.log.exists():
        parser.error(f"{args.log} already exists")

    # Escape cancels the prompt. Without this, curses waits a second for the
    # rest of an escape sequence, and the heartbeat with it.
    curses.set_escdelay(25)
    try:
        with (
            can.Bus(
                interface=args.interface, channel=args.channel, bitrate=BITRATE
            ) as bus,
            can.CanutilsLogWriter(args.log, channel=args.channel or "can0") as log,
        ):
            curses.wrapper(lambda screen: run(Bench(bus, log), screen))
    except (can.CanError, OSError) as error:
        print(f"bench: {error}", file=sys.stderr)
        return 1
    finally:
        if args.log.exists():
            print(f"log: {args.log}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
