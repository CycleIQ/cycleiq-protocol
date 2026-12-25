"""Runs tools/bench.py against a scripted fake ESC on python-can's virtual bus."""

import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT / "python"), str(ROOT / "tools")]

import bench  # noqa: E402
import can  # noqa: E402
import cycleiq_protocol as protocol  # noqa: E402
from cycleiq_protocol import (  # noqa: E402
    Command,
    CommandResult,
    ConfigRequestOp,
    PowerState,
)
from cycleiq_protocol.display import ConfigAnswered  # noqa: E402

INFO_PAGES = (
    {"page": 0, "proto_major": 1, "proto_minor": 0, "hw_variant": 2, "param_layout": 1},
    {
        "page": 1, "app_major": 1, "app_minor": 2, "app_patch": 3,
        "modes_available": 0b11, "gear_count": 5, "capabilities": 0b1000001,
    },
    {"page": 2, "rider_param_id_end": 9},
)  # fmt: skip


class FakeEsc:
    """Just enough scripted answers for a session; not an ESC simulator."""

    def __init__(self, bus):
        self.bus = bus
        self.boot_id = 1000
        self.awake = False
        self.answers_commands = True
        self.received = []

    def step(self, now_ms):
        while frame := self.bus.recv(0):
            name = protocol.DATABASE.get_message_by_frame_id(frame.arbitration_id).name
            fields = protocol.decode(name, frame.data)
            self.received.append((now_ms, name, fields))
            self._on_frame(name, fields)
        if self.awake and now_ms % 50 == 0:
            self.send("LIVE", {
                "speed_ckph": 2530, "power_w": 250, "battery_current_da": 52,
                "motor_current_da": -7,
            })  # fmt: skip

    def _on_frame(self, name, fields):
        if name == "OFF":
            self.awake = False
        elif name == "HEARTBEAT" and not self.awake:
            self.awake = True
            self.boot_id += 1
            self.gear = self.last_seq = self.last_result = 0
            self._send_info()
            self._send_state()
        elif name == "COMMAND" and self.awake and self.answers_commands:
            if fields["seq"] != self.last_seq:
                self.last_seq = fields["seq"]
                self.last_result = self._apply(fields["cmd"])
            self._send_state()
        elif name == "CONFIG_REQUEST" and fields["op"] == ConfigRequestOp.READ:
            self.send("CONFIG_RESPONSE", {
                "op": 0, "txn": fields["txn"], "param_id": fields["param_id"],
                "status": 0, "read_value": 250,
            })  # fmt: skip

    def _apply(self, command):
        if command == Command.SYNC:
            self._send_info()
        elif command == Command.GEAR_UP:
            self.gear += 1
        else:
            return CommandResult.UNAVAILABLE
        return CommandResult.APPLIED

    def _send_info(self):
        first, *others = INFO_PAGES
        self.send("INFO", first | {"boot_id": self.boot_id})
        for page in others:
            self.send("INFO", page)

    def _send_state(self):
        self.send("STATE", {
            "gear": self.gear, "mode": 1, "ride_mode": 0, "walk_active": 0,
            "brake": 0, "throttle": 0, "power_state": PowerState.READY,
            "limit_reason": 1, "faults": 0b100, "vesc_fault": 0,
            "cmd_seq": self.last_seq, "cmd_result": self.last_result,
        })  # fmt: skip

    def send(self, name, fields):
        self.bus.send(
            can.Message(
                arbitration_id=protocol.DATABASE.get_message_by_name(name).frame_id,
                data=protocol.encode(name, fields),
            )
        )


class BenchTest(unittest.TestCase):
    def setUp(self):
        self.now_ms = 0
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.log_path = Path(folder.name) / "session.log"
        self.log = can.CanutilsLogWriter(self.log_path)
        self.addCleanup(self.log.stop)
        self.bus = self.open_bus()
        self.esc = FakeEsc(self.open_bus())
        self.bench = bench.Bench(self.bus, self.log, clock_ms=lambda: self.now_ms)

    def open_bus(self):
        bus = can.Bus(interface="virtual", channel=self.id())
        self.addCleanup(bus.shutdown)
        return bus

    def run_for(self, duration_ms):
        for _ in range(duration_ms // 5):
            for _ in range(8):  # one frame each
                self.bench.step()
            self.esc.step(self.now_ms)
            self.now_ms += 5

    def received_at(self, name):
        return [at for at, received, _ in self.esc.received if received == name]

    def screen(self):
        return "\n".join(self.bench.render(width=118))

    def notes(self):
        return [text for text, _ in self.bench.notes]

    def type_config(self, line):
        for key in [":", *line, "\n"]:
            self.bench.press(key)

    def test_session(self):
        self.run_for(100)
        self.assertIn("ESC boot id 1001", self.screen())

        self.bench.press("KEY_UP")
        self.bench.press("y")
        self.type_config("read 3")
        self.run_for(300)
        self.assertEqual(
            self.notes(),
            [
                "new ESC boot id 1001",
                "command 2 GEAR_UP: APPLIED",
                "config read 3: OK, read_value 250",
                "command 3 SET_MODE HYBRID: UNAVAILABLE",
            ],
        )
        self.assertRegex(self.screen(), r"state +gear 1 +mode TORQUE")

        self.bench.press("o")
        self.run_for(1500)
        self.assertFalse(self.esc.awake)
        self.assertIn("ESC lost: no frames for 1 s", self.notes())
        self.bench.press("h")
        self.run_for(100)
        self.assertIn("ESC boot id 1002", self.screen())

        self.bench.press("q")
        self.assertFalse(self.bench.finished)
        self.run_for(200)
        self.assertTrue(self.bench.finished)
        self.assertEqual(len(self.received_at("OFF")), 6)

    def test_a_resent_command_is_applied_once(self):
        self.run_for(100)
        self.esc.answers_commands = False
        self.bench.press("KEY_UP")
        self.run_for(250)
        self.esc.answers_commands = True
        self.run_for(100)
        self.assertGreater(len(self.received_at("COMMAND")), 2)
        self.assertEqual(self.esc.gear, 1)
        self.assertIn("command 2 GEAR_UP: APPLIED", self.notes())

    def test_telemetry_is_shown_in_units_and_blanks_when_stale(self):
        self.run_for(100)
        screen = self.screen()
        for shown in (
            "speed 25.30 km/h",
            "battery_current 5.2 A",
            "motor_current -0.7 A",
            "limit_reason SPEED_LIMIT",
            "faults SENSOR_FAULT",
            "modes_available PAS+TORQUE",
            "capabilities CONFIG_CHANNEL+WHEEL_SPEED_SENSOR",
            "distance --",
        ):
            self.assertIn(shown, screen)
        self.esc.awake = False
        self.now_ms += 200
        self.assertIn("speed --", self.screen())

    def test_walk_runs_from_the_first_press_until_the_key_repeats_stop(self):
        self.run_for(100)
        self.bench.press("w")
        self.run_for(650)
        for _ in range(10):
            self.bench.press("w")
            self.run_for(40)
        released_ms = self.now_ms
        self.run_for(1000)
        walk = self.received_at("WALK")
        gaps = {later - earlier for earlier, later in zip(walk, walk[1:])}
        self.assertEqual(gaps, {100})
        self.assertGreater(walk[-1], released_ms - 100)
        self.assertLessEqual(walk[-1], released_ms + 150)

    def test_stopping_the_heartbeat_stops_nothing_else(self):
        self.run_for(100)
        self.bench.press("h")
        heartbeats = len(self.received_at("HEARTBEAT"))
        self.bench.press("KEY_UP")
        self.run_for(1000)
        self.assertEqual(len(self.received_at("HEARTBEAT")), heartbeats)
        self.assertIn("heartbeat STOPPED", self.screen())
        self.assertIn("command 2 GEAR_UP: APPLIED", self.notes())
        self.bench.press("h")
        self.run_for(100)
        self.assertGreater(len(self.received_at("HEARTBEAT")), heartbeats)

    def test_bad_config_input_is_refused_and_sends_nothing(self):
        self.run_for(100)
        for line in ("", "read", "read x", "write 3", "write 3 2.5", "write 70000 1"):
            self.bench.notes.clear()
            self.type_config(line)
            with self.subTest(line):
                self.assertIn("refused", self.notes()[0])
        self.run_for(100)
        self.assertEqual(self.received_at("CONFIG_REQUEST"), [])

    def test_prompt_edits_and_cancels(self):
        for key in (":", "q", "w", "KEY_UP", "KEY_BACKSPACE"):
            self.bench.press(key)
        self.assertIn("config> q_", self.screen())
        self.bench.press("\x1b")
        self.assertNotIn("config>", self.screen())
        self.assertFalse(self.bench.finished)

    def test_survives_a_bus_that_cannot_send(self):
        def fail(message, timeout=None):
            raise can.CanOperationError("Transmit buffer full")

        send, self.bus.send = self.bus.send, fail
        self.run_for(1000)
        self.assertEqual(self.notes(), ["not sent: Transmit buffer full"])
        self.bus.send = send
        self.run_for(200)
        self.assertIn("ESC boot id 1001", self.screen())

    def test_ignores_frames_with_standard_ids_but_logs_them(self):
        self.esc.bus.send(
            can.Message(arbitration_id=0x123, is_extended_id=False, data=[1])
        )
        self.run_for(10)
        self.assertEqual(self.notes(), ["new ESC boot id 1001"])
        self.log.stop()
        self.assertIn(" 123#01 ", self.log_path.read_text())

    def test_log_replays_through_the_dbc(self):
        self.run_for(100)
        self.bench.press("KEY_UP")
        self.run_for(500)
        self.log.stop()

        with can.LogReader(self.log_path) as reader:
            logged = [
                (
                    message.is_rx,
                    protocol.DATABASE.get_message_by_frame_id(message.arbitration_id),
                    message,
                )
                for message in reader
            ]
        sent = [
            (message.name, protocol.decode(message.name, frame.data))
            for is_rx, message, frame in logged
            if not is_rx
        ]
        self.assertEqual(
            sent, [(name, fields) for _, name, fields in self.esc.received]
        )
        received = {message.name for is_rx, message, _ in logged if is_rx}
        self.assertEqual(received, {"INFO", "STATE", "LIVE"})
        times = [frame.timestamp for _, _, frame in logged]
        self.assertEqual(times, sorted(times))


class DescribeTest(unittest.TestCase):
    def answer(self, op, response, **request):
        request = {"op": op, "txn": 1, "param_id": 7} | request
        header = {"op": 0, "txn": 1, "param_id": 7}
        return bench.describe(ConfigAnswered(request, header | response))

    def test_config_answers(self):
        self.assertEqual(
            self.answer(
                ConfigRequestOp.DESCRIBE,
                {
                    "status": 0, "kind": 0, "decimals": 1, "unit": 2,
                    "flags": 0b101, "min": 0, "max": 250,
                },
            ),
            "config describe 7: OK, kind INTEGER, decimals 1, unit KM_H, "
            "flags APPLIES_AT_OFF_ON+0x4, min 0, max 250",
        )  # fmt: skip
        self.assertEqual(
            self.answer(
                ConfigRequestOp.WRITE, {"status": 3, "write_value": 250}, value=999
            ),
            "config write 7 999: OUT_OF_RANGE, write_value 250",
        )
        self.assertEqual(
            self.answer(ConfigRequestOp.READ, {"status": 99, "read_value": 0}),
            "config read 7: 99",
        )


if __name__ == "__main__":
    unittest.main()
