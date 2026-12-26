"""The display's side of protocol v1 (docs/spec.md), for tools and tests.

Display decides which frames to send and which telemetry is still fresh. It
has no clock, bus or terminal: the caller passes the time in milliseconds,
hands in every received frame, and sends what poll() returns.

    display = Display(report=print)
    display.receive(frame_id, data, now_ms)
    for frame in display.poll(now_ms):
        send(frame.frame_id, frame.data)
"""

from collections import deque
from collections.abc import Callable, Mapping
from dataclasses import dataclass
from enum import Enum

from cantools.database import DecodeError

from cycleiq_protocol import (
    DATABASE,
    Command,
    ConfigRequestOp,
    ConfigResponseOp,
    ConfigStatus,
    OffReason,
    decode,
    encode,
)

PROTOCOL_MAJOR = 1
PROTOCOL_MINOR = 0

SYNC_PERIOD_MS = 1000
ESC_LOST_MS = 1000
STALE_PERIODS = 3

COMMAND_RESEND_MS = 100
COMMAND_RESENDS = 5
COMMAND_QUEUE_LENGTH = 4

CONFIG_RESEND_MS = 200
CONFIG_RESENDS = 3

OFF_PERIOD_MS = 50
OFF_FRAMES = 3

# The telemetry that is kept, and the signal that selects its page.
_PAGE_SIGNALS = {
    "STATE": None,
    "LIVE": None,
    "RIDER": None,
    "BATTERY": None,
    "THERMALS": None,
    "COUNTERS": "counter",
    "INFO": "page",
}


class Refused(Exception):
    """The display may not do this now; nothing was sent."""


class Power(Enum):
    ON = "on"
    SWITCHING_OFF = "switching off"
    OFF = "off"


class Failure(Enum):
    NO_ANSWER = "no answer"
    CANCELLED = "cancelled"


@dataclass(frozen=True)
class Frame:
    frame_id: int
    data: bytes


# What Display reports.


@dataclass(frozen=True)
class RideCommand:
    seq: int
    command: Command
    arg: int


@dataclass(frozen=True)
class CommandAnswered:
    command: RideCommand
    result: int


@dataclass(frozen=True)
class CommandFailed:
    command: RideCommand
    why: Failure


@dataclass(frozen=True)
class ConfigAnswered:
    request: Mapping[str, int]
    # The response's fields; for DESCRIBE, those of all its frames.
    response: Mapping[str, int | None]


@dataclass(frozen=True)
class ConfigFailed:
    request: Mapping[str, int]
    why: Failure


@dataclass(frozen=True)
class StoreFailed:
    param_id: int


@dataclass(frozen=True)
class NewBootId:
    boot_id: int


@dataclass(frozen=True)
class EscLost:
    pass


@dataclass(frozen=True)
class BadFrame:
    message: str
    why: str


Event = (
    CommandAnswered
    | CommandFailed
    | ConfigAnswered
    | ConfigFailed
    | StoreFailed
    | NewBootId
    | EscLost
    | BadFrame
)
Report = Callable[[Event], None]


class Display:
    """A display that is switched on when it is created."""

    def __init__(self, report: Report):
        self._report = report
        self.power = Power.ON
        self.heartbeat_running = True
        self.walking = False
        # The ESC boot id last seen; 0 = none.
        self.boot_id = 0

        # (message, page) -> (fields, receive time)
        self._received: dict[tuple[str, int | None], tuple[dict, int]] = {}
        self._last_esc_frame_ms: int | None = None

        self._heartbeat_timer = _Periodic(
            DATABASE.get_message_by_name("HEARTBEAT").cycle_time
        )
        self._heartbeat_seq = 0
        self._walk_timer = _Periodic(DATABASE.get_message_by_name("WALK").cycle_time)
        self._walk_counter = 0
        self._sync_timer = _Periodic(SYNC_PERIOD_MS)
        self._off_timer = _Periodic(OFF_PERIOD_MS)
        self._off_frames_left = 0
        self._off_reason = OffReason.RIDER
        self._commands = _CommandSender(report)
        self._config = _ConfigClient(report)

    # What the rider does

    def switch_off(self, reason: OffReason = OffReason.RIDER) -> None:
        """Send OFF; from here on, nothing else. Allowed again when off."""
        if self.power is Power.SWITCHING_OFF:
            raise Refused("already switching off")
        self._cancel_requests()
        self.power = Power.SWITCHING_OFF
        self._off_reason = reason
        self._off_frames_left = OFF_FRAMES
        self._off_timer.restart()

    def switch_on(self) -> None:
        if self.power is not Power.OFF:
            raise Refused(f"the display is {self.power.value}")
        self.power = Power.ON
        self.heartbeat_running = True
        self.boot_id = 0
        self._forget_esc()

    def command(self, command: Command, arg: int = 0) -> None:
        self._require_compatible_esc()
        self._commands.submit(command, arg)

    def start_walk(self) -> None:
        self._require_compatible_esc()
        if not self.walking:
            self.walking = True
            self._walk_timer.restart()

    def stop_walk(self) -> None:
        self.walking = False

    def request_config(
        self, op: ConfigRequestOp, param_id: int, value: int | None = None
    ) -> None:
        """Start a config transaction; value is for WRITE only.

        Raises EncodeError if the parameter id or value doesn't fit the frame.
        """
        self._require_compatible_esc()
        self._config.request(op, param_id, value)

    # What the display knows

    def esc_major(self) -> int | None:
        """The ESC's protocol major, or None until info page 0 arrives."""
        info, _ = self._received.get(("INFO", 0), ({}, 0))
        return info.get("proto_major")

    def telemetry(self, message_name: str, now_ms: int) -> dict[str, int | None]:
        """The fields of a message, all its pages together.

        Fields that are stale or never arrived are left out.
        """
        # Info has no period: it never goes stale within a boot id.
        period_ms = DATABASE.get_message_by_name(message_name).cycle_time
        fresh = {}
        for (name, _), (fields, received_ms) in self._received.items():
            if name == message_name and (
                not period_ms or now_ms - received_ms <= STALE_PERIODS * period_ms
            ):
                fresh |= fields
        return fresh

    # The bus

    def receive(self, frame_id: int, data: bytes, now_ms: int) -> None:
        """Take in a frame. Any but the ESC's v1 frames are ignored."""
        try:
            message = DATABASE.get_message_by_frame_id(frame_id)
        except KeyError:
            return
        if message.senders != ["ESC"]:
            return
        try:
            fields = decode(message.name, data)
        except DecodeError as error:
            self._report(BadFrame(message.name, str(error)))
            return

        self._last_esc_frame_ms = now_ms
        boot_id = fields.get("boot_id", self.boot_id)
        if boot_id != self.boot_id:
            self._forget_esc()
            self.boot_id = boot_id
            self._report(NewBootId(boot_id))

        if message.name in _PAGE_SIGNALS:
            page = fields.get(_PAGE_SIGNALS[message.name])
            self._received[message.name, page] = (fields, now_ms)
        if message.name == "STATE":
            self._commands.on_state(fields)
        elif message.name == "CONFIG_RESPONSE":
            self._config.on_response(fields)

    def poll(self, now_ms: int) -> list[Frame]:
        """The frames to send now."""
        self._check_esc_lost(now_ms)
        if self.power is Power.OFF:
            return []
        if self.power is Power.SWITCHING_OFF:
            return self._poll_off(now_ms)

        frames = []
        if self.heartbeat_running and self._heartbeat_timer.due(now_ms):
            frames.append(self._next_heartbeat())
        if self.esc_major() is None:
            # Not queued: repeating it every second is its resend.
            if self._sync_timer.due(now_ms):
                sync = self._commands.number(Command.SYNC, 0)
                frames.append(_command_frame(sync))
        elif self.esc_major() == PROTOCOL_MAJOR:
            if self.walking and self._walk_timer.due(now_ms):
                frames.append(self._next_walk())
            frames += self._commands.poll(now_ms)
            frames += self._config.poll(now_ms)
        return frames

    def _poll_off(self, now_ms: int) -> list[Frame]:
        if not self._off_timer.due(now_ms):
            return []
        self._off_frames_left -= 1
        if self._off_frames_left == 0:
            self.power = Power.OFF
        return [_frame("OFF", {"reason": self._off_reason})]

    def _next_heartbeat(self) -> Frame:
        self._heartbeat_seq = (self._heartbeat_seq + 1) % 256
        return _frame(
            "HEARTBEAT",
            {
                "proto_major": PROTOCOL_MAJOR,
                "proto_minor": PROTOCOL_MINOR,
                "seq": self._heartbeat_seq,
                "esc_boot_id": self.boot_id,
            },
        )

    def _next_walk(self) -> Frame:
        self._walk_counter = (self._walk_counter + 1) % 256
        return _frame("WALK", {"counter": self._walk_counter})

    def _require_compatible_esc(self) -> None:
        if self.power is not Power.ON:
            raise Refused(f"the display is {self.power.value}")
        if self.esc_major() is None:
            raise Refused("no info from the ESC yet")
        if self.esc_major() != PROTOCOL_MAJOR:
            raise Refused(f"update required: the ESC speaks v{self.esc_major()}")

    def _check_esc_lost(self, now_ms: int) -> None:
        if (
            self._last_esc_frame_ms is not None
            and now_ms - self._last_esc_frame_ms >= ESC_LOST_MS
        ):
            self._last_esc_frame_ms = None
            self._forget_esc()
            self._report(EscLost())

    def _forget_esc(self) -> None:
        """Blank everything, info included, so syncing starts again."""
        self._cancel_requests()
        self._received.clear()
        self._sync_timer.restart()

    def _cancel_requests(self) -> None:
        self.walking = False
        self._commands.cancel()
        self._config.cancel()


class _CommandSender:
    """Ride commands: numbered, one in flight, resent until STATE echoes it."""

    def __init__(self, report: Report):
        self._report = report
        self._last_seq = 0
        self._waiting: deque[RideCommand] = deque()
        self._in_flight: RideCommand | None = None
        self._resender: _Resender | None = None

    def number(self, command: Command, arg: int) -> RideCommand:
        self._last_seq = self._last_seq % 255 + 1
        return RideCommand(self._last_seq, command, arg)

    def submit(self, command: Command, arg: int) -> None:
        if len(self._waiting) == COMMAND_QUEUE_LENGTH:
            raise Refused("the command queue is full")
        self._waiting.append(self.number(command, arg))

    def on_state(self, state: Mapping[str, int | None]) -> None:
        if self._in_flight and state["cmd_seq"] == self._in_flight.seq:
            answered, self._in_flight = self._in_flight, None
            self._report(CommandAnswered(answered, state["cmd_result"]))

    def poll(self, now_ms: int) -> list[Frame]:
        if self._in_flight and self._resender.gave_up(now_ms):
            failed, self._in_flight = self._in_flight, None
            self._report(CommandFailed(failed, Failure.NO_ANSWER))
        if not self._in_flight:
            if not self._waiting:
                return []
            self._in_flight = self._waiting.popleft()
            self._resender = _Resender(
                _command_frame(self._in_flight), COMMAND_RESEND_MS, COMMAND_RESENDS
            )
        return self._resender.poll(now_ms)

    def cancel(self) -> None:
        cancelled = [self._in_flight] if self._in_flight else []
        cancelled += self._waiting
        self._in_flight = None
        self._waiting.clear()
        for command in cancelled:
            self._report(CommandFailed(command, Failure.CANCELLED))


# The response frames that make up an answer with status OK. With any other
# status, the first one is the whole answer.
_CONFIG_ANSWER_OPS = {
    ConfigRequestOp.READ: {ConfigResponseOp.READ},
    ConfigRequestOp.WRITE: {ConfigResponseOp.WRITE},
    ConfigRequestOp.DESCRIBE: {
        ConfigResponseOp.DESC_META,
        ConfigResponseOp.DESC_MIN,
        ConfigResponseOp.DESC_MAX,
    },
}


class _ConfigClient:
    """Config transactions: one at a time, resent until fully answered."""

    def __init__(self, report: Report):
        self._report = report
        self._last_txn = 0
        self._request: dict[str, int] | None = None
        self._resender: _Resender | None = None
        self._received_ops: set[int] = set()
        self._answer: dict[str, int | None] = {}  # merged from _received_ops

    def request(self, op: ConfigRequestOp, param_id: int, value: int | None) -> None:
        if self._request:
            raise Refused("a config request is still waiting for its answer")
        txn = self._last_txn % 15 + 1
        request = {"op": op, "txn": txn, "param_id": param_id}
        if value is not None:
            request["value"] = value
        frame = _frame("CONFIG_REQUEST", request)

        self._last_txn = txn
        self._request = request
        self._received_ops = set()
        self._answer = {}
        self._resender = _Resender(frame, CONFIG_RESEND_MS, CONFIG_RESENDS)

    def on_response(self, response: Mapping[str, int | None]) -> None:
        if response["txn"] == 0:
            if (
                response["op"] == ConfigResponseOp.WRITE
                and response["status"] == ConfigStatus.STORE_FAILED
            ):
                self._report(StoreFailed(response["param_id"]))
            return
        if not self._request or any(
            response[field] != self._request[field] for field in ("txn", "param_id")
        ):
            return
        needed_ops = _CONFIG_ANSWER_OPS[self._request["op"]]
        if response["op"] not in needed_ops:
            return
        self._received_ops.add(response["op"])
        self._answer |= response
        if response["status"] == ConfigStatus.OK and self._received_ops != needed_ops:
            return
        answered, self._request = self._request, None
        self._report(ConfigAnswered(answered, self._answer))

    def poll(self, now_ms: int) -> list[Frame]:
        if not self._request:
            return []
        if self._resender.gave_up(now_ms):
            self._fail(Failure.NO_ANSWER)
            return []
        return self._resender.poll(now_ms)

    def cancel(self) -> None:
        if self._request:
            self._fail(Failure.CANCELLED)

    def _fail(self, why: Failure) -> None:
        failed, self._request = self._request, None
        self._report(ConfigFailed(failed, why))


class _Periodic:
    """Due at once, then every period."""

    def __init__(self, period_ms: int):
        self._period_ms = period_ms
        self._due_ms: int | None = None

    def restart(self) -> None:
        self._due_ms = None

    def due(self, now_ms: int) -> bool:
        if self._due_ms is None or now_ms >= self._due_ms + self._period_ms:
            # The first time, or after a long gap: don't catch up in a burst.
            self._due_ms = now_ms
        elif now_ms < self._due_ms:
            return False
        self._due_ms += self._period_ms
        return True


class _Resender:
    """One frame, sent at once and then again a limited number of times."""

    def __init__(self, frame: Frame, interval_ms: int, resends: int):
        self._frame = frame
        self._sends_left = 1 + resends
        self._interval_ms = interval_ms
        self._due_ms: int | None = None

    def gave_up(self, now_ms: int) -> bool:
        """Whether the last resend has gone unanswered for an interval."""
        return self._sends_left == 0 and now_ms >= self._due_ms

    def poll(self, now_ms: int) -> list[Frame]:
        if self._sends_left == 0 or (
            self._due_ms is not None and now_ms < self._due_ms
        ):
            return []
        self._sends_left -= 1
        self._due_ms = now_ms + self._interval_ms
        return [self._frame]


def _command_frame(command: RideCommand) -> Frame:
    return _frame(
        "COMMAND",
        {"seq": command.seq, "cmd": command.command, "arg": command.arg},
    )


def _frame(message_name: str, fields: Mapping[str, int | None]) -> Frame:
    message = DATABASE.get_message_by_name(message_name)
    return Frame(message.frame_id, encode(message_name, fields))
