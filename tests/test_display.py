"""Tests the display's side of the protocol (docs/spec.md) in Python."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "python"))

import cycleiq_protocol as protocol  # noqa: E402
from cantools.database import EncodeError  # noqa: E402
from cycleiq_protocol import Command, ConfigRequestOp  # noqa: E402
from cycleiq_protocol.display import (  # noqa: E402
    BadFrame,
    CommandAnswered,
    CommandFailed,
    ConfigAnswered,
    ConfigFailed,
    Display,
    EscLost,
    Failure,
    Power,
    Refused,
    StoreFailed,
)

INFO_0 = {
    "page": 0, "proto_major": 1, "proto_minor": 0, "hw_variant": 2,
    "boot_id": 1000, "param_layout": 1,
}  # fmt: skip
STATE = {
    "gear": 0, "mode": 0, "ride_mode": 0, "walk_active": 0, "brake": 0,
    "throttle": 0, "power_state": 2, "limit_reason": 0, "faults": 0,
    "vesc_fault": 0, "cmd_seq": 0, "cmd_result": 0,
}  # fmt: skip
LIVE = {
    "speed_ckph": 2530, "power_w": 0, "battery_current_da": 0,
    "motor_current_da": 0,
}  # fmt: skip
THERMALS = {"motor_c": 20, "fet_c": 30}


class DisplayTest(unittest.TestCase):
    """Runs a display 10 ms at a time and records what it sends."""

    def setUp(self):
        self.now_ms = 0
        self.events = []
        self.display = Display(self.events.append)

    def receive(self, message_name, fields):
        frame_id = protocol.DATABASE.get_message_by_name(message_name).frame_id
        data = protocol.encode(message_name, fields)
        self.display.receive(frame_id, data, self.now_ms)

    def run_for(self, duration_ms, esc_alive=True):
        """The frames sent meanwhile, as (time, message name, fields)."""
        sent = []
        for _ in range(duration_ms // 10):
            if esc_alive:
                self.receive("THERMALS", THERMALS)
            for frame in self.display.poll(self.now_ms):
                name = protocol.DATABASE.get_message_by_frame_id(frame.frame_id).name
                sent.append((self.now_ms, name, protocol.decode(name, frame.data)))
            self.now_ms += 10
        return sent

    def connect(self):
        """Get past the first sync, with a compatible ESC."""
        self.run_for(10)
        self.receive("INFO", INFO_0)
        self.events.clear()


def named(message_name, sent):
    return [(at, fields) for at, name, fields in sent if name == message_name]


class SessionTest(DisplayTest):
    def test_heartbeat_every_100_ms_with_the_boot_id_from_info(self):
        before = named("HEARTBEAT", self.run_for(200, esc_alive=False))
        self.receive("INFO", INFO_0)
        after = named("HEARTBEAT", self.run_for(200))
        self.assertEqual([at for at, _ in before + after], [0, 100, 200, 300])
        self.assertEqual([hb["seq"] for _, hb in before + after], [1, 2, 3, 4])
        self.assertEqual(
            [hb["esc_boot_id"] for _, hb in before + after], [0, 0, 1000, 1000]
        )
        self.assertEqual(
            (before[0][1]["proto_major"], before[0][1]["proto_minor"]), (1, 0)
        )

    def test_heartbeat_seq_wraps_to_0(self):
        seqs = [hb["seq"] for _, hb in named("HEARTBEAT", self.run_for(25_700))]
        self.assertEqual(seqs[253:257], [254, 255, 0, 1])

    def test_late_polls_keep_the_heartbeat_schedule_but_never_burst(self):
        self.display.poll(0)
        sent_at = [
            at
            for at in (90, 130, 190, 200, 1000, 1010, 1100)
            if any(
                protocol.DATABASE.get_message_by_frame_id(f.frame_id).name
                == "HEARTBEAT"
                for f in self.display.poll(at)
            )
        ]
        self.assertEqual(sent_at, [130, 200, 1000, 1100])

    def test_syncs_every_second_until_info_and_sends_nothing_else(self):
        sent = self.run_for(2500, esc_alive=False)
        commands = named("COMMAND", sent)
        self.assertEqual([at for at, _ in commands], [0, 1000, 2000])
        self.assertEqual({c["cmd"] for _, c in commands}, {Command.SYNC})
        self.assertEqual([c["seq"] for _, c in commands], [1, 2, 3])
        self.assertEqual({name for _, name, _ in sent}, {"HEARTBEAT", "COMMAND"})
        for request in (
            lambda: self.display.command(Command.GEAR_UP),
            self.display.start_walk,
            lambda: self.display.request_config(ConfigRequestOp.READ, 1),
        ):
            with self.assertRaises(Refused):
                request()

        self.receive("INFO", INFO_0)
        self.assertEqual(named("COMMAND", self.run_for(3000)), [])

    def test_a_different_major_gets_heartbeats_and_off_only(self):
        self.connect()
        self.display.command(Command.GEAR_UP)
        self.receive("INFO", INFO_0 | {"proto_major": 2})
        for request in (
            lambda: self.display.command(Command.GEAR_UP),
            self.display.start_walk,
            lambda: self.display.request_config(ConfigRequestOp.READ, 1),
        ):
            with self.assertRaises(Refused):
                request()
        sent = self.run_for(2000)
        self.assertEqual({name for _, name, _ in sent}, {"HEARTBEAT"})
        self.display.switch_off()
        self.assertEqual(len(named("OFF", self.run_for(200))), 3)

    def test_a_different_minor_is_compatible(self):
        self.receive("INFO", INFO_0 | {"proto_minor": 9})
        self.display.command(Command.GEAR_UP)

    def test_off_three_times_50_ms_apart_then_silence(self):
        self.connect()
        self.display.command(Command.GEAR_UP)
        self.display.start_walk()
        started_ms = self.now_ms
        self.display.switch_off()
        self.assertFalse(self.display.walking)
        self.assertEqual([e.why for e in self.events], [Failure.CANCELLED])
        sent = self.run_for(2000)
        self.assertEqual(
            sent,
            [(started_ms + n * 50, "OFF", {"reason": 0}) for n in range(3)],
        )
        self.assertIs(self.display.power, Power.OFF)

    def test_switching_on_again_starts_a_new_session(self):
        self.connect()
        self.display.switch_off()
        with self.assertRaises(Refused):
            self.display.switch_on()
        self.run_for(200)
        self.display.switch_on()
        first = self.run_for(10)
        self.assertEqual(named("HEARTBEAT", first)[0][1]["esc_boot_id"], 0)
        self.assertEqual(named("COMMAND", first)[0][1]["cmd"], Command.SYNC)

    def test_stopped_heartbeat_starts_again_without_a_burst(self):
        self.connect()
        self.display.heartbeat_running = False
        self.assertEqual(self.run_for(1000), [])
        self.display.heartbeat_running = True
        self.assertEqual(len(named("HEARTBEAT", self.run_for(100))), 1)

    def test_esc_lost_after_1_s_of_silence(self):
        self.connect()
        self.run_for(10)
        self.display.command(Command.GEAR_UP)
        self.display.request_config(ConfigRequestOp.READ, 1)
        self.display.start_walk()
        self.run_for(990, esc_alive=False)
        self.assertNotIn(EscLost(), self.events)
        self.assertTrue(self.display.walking)

        sent = self.run_for(1500, esc_alive=False)
        self.assertEqual(self.events.count(EscLost()), 1)
        self.assertEqual({name for _, name, _ in sent}, {"HEARTBEAT", "COMMAND"})
        self.assertEqual(
            [c["cmd"] for _, c in named("COMMAND", sent)], [Command.SYNC] * 2
        )
        self.assertEqual(self.display.telemetry("INFO", self.now_ms), {})

    def test_requests_in_flight_are_cancelled_when_the_esc_reboots(self):
        self.connect()
        self.display.command(Command.GEAR_UP)
        self.display.command(Command.GEAR_UP)
        self.display.request_config(ConfigRequestOp.WRITE, 1, 5)
        self.display.start_walk()
        self.run_for(10)
        self.receive("COUNTERS", {"counter": 0, "boot_id": 1001, "distance_m": 0})
        failures = [
            e.why for e in self.events if isinstance(e, CommandFailed | ConfigFailed)
        ]
        self.assertEqual(failures, [Failure.CANCELLED] * 3)
        self.assertFalse(self.display.walking)
        # The info read from the previous boot is not trusted.
        sent = self.run_for(100)
        self.assertEqual([c["cmd"] for _, c in named("COMMAND", sent)], [Command.SYNC])
        self.assertEqual(self.display.boot_id, 1001)


class CommandTest(DisplayTest):
    def setUp(self):
        super().setUp()
        self.connect()

    def test_resent_every_100_ms_with_one_seq_until_echoed(self):
        self.display.command(Command.SET_MODE, 1)
        started_ms = self.now_ms
        sent = named("COMMAND", self.run_for(250))
        self.assertEqual([at - started_ms for at, _ in sent], [0, 100, 200])
        self.assertEqual({(c["seq"], c["cmd"], c["arg"]) for _, c in sent}, {(2, 3, 1)})

        self.receive("STATE", STATE | {"cmd_seq": 1, "cmd_result": 1})
        self.assertEqual(self.events, [])
        self.receive("STATE", STATE | {"cmd_seq": 2, "cmd_result": 3})
        [answered] = self.events
        self.assertIsInstance(answered, CommandAnswered)
        self.assertEqual((answered.command.seq, answered.result), (2, 3))
        self.assertEqual(named("COMMAND", self.run_for(500)), [])

    def test_dropped_after_5_resends_then_the_next_one_goes(self):
        self.display.command(Command.GEAR_UP)
        self.display.command(Command.GEAR_DOWN)
        started_ms = self.now_ms
        sent = named("COMMAND", self.run_for(610))
        self.assertEqual(
            [(at - started_ms, c["seq"]) for at, c in sent],
            [(0, 2), (100, 2), (200, 2), (300, 2), (400, 2), (500, 2), (600, 3)],
        )
        [failed] = self.events
        self.assertEqual((failed.command.seq, failed.why), (2, Failure.NO_ANSWER))

    def test_queue_holds_4_behind_the_one_in_flight(self):
        self.display.command(Command.GEAR_UP)
        self.run_for(10)
        for _ in range(4):
            self.display.command(Command.GEAR_UP)
        with self.assertRaises(Refused):
            self.display.command(Command.GEAR_UP)

    def test_seq_wraps_from_255_to_1(self):
        seqs = []
        for _ in range(256):
            self.display.command(Command.SYNC)
            [(_, command)] = named("COMMAND", self.run_for(10))
            seqs.append(command["seq"])
            self.receive("STATE", STATE | {"cmd_seq": seqs[-1], "cmd_result": 1})
        self.assertEqual(seqs[252:], [254, 255, 1, 2])


class WalkTest(DisplayTest):
    def test_walk_every_100_ms_with_a_changing_counter_while_held(self):
        self.connect()
        started_ms = self.now_ms
        self.display.start_walk()
        held = named("WALK", self.run_for(250))
        self.display.stop_walk()
        self.assertEqual([at - started_ms for at, _ in held], [0, 100, 200])
        self.assertEqual([w["counter"] for _, w in held], [1, 2, 3])
        self.assertEqual(named("WALK", self.run_for(500)), [])


class ConfigTest(DisplayTest):
    HEADER = {"txn": 1, "param_id": 7, "status": 0}
    META = HEADER | {"op": 2, "kind": 0, "decimals": 1, "unit": 2, "flags": 0}

    def setUp(self):
        super().setUp()
        self.connect()

    def test_read_is_resent_until_its_own_response(self):
        self.display.request_config(ConfigRequestOp.READ, 7)
        started_ms = self.now_ms
        sent = named("CONFIG_REQUEST", self.run_for(250))
        self.assertEqual([at - started_ms for at, _ in sent], [0, 200])
        self.assertEqual([r for _, r in sent], [{"op": 0, "txn": 1, "param_id": 7}] * 2)

        response = self.HEADER | {"op": 0, "read_value": 250}
        self.receive("CONFIG_RESPONSE", response | {"txn": 2})
        self.receive("CONFIG_RESPONSE", response | {"param_id": 8})
        self.assertEqual(self.events, [])
        self.receive("CONFIG_RESPONSE", response)
        [answered] = self.events
        self.assertIsInstance(answered, ConfigAnswered)
        self.assertEqual(answered.response["read_value"], 250)
        self.assertEqual(named("CONFIG_REQUEST", self.run_for(500)), [])

    def test_no_answer_after_3_resends(self):
        self.display.request_config(ConfigRequestOp.WRITE, 7, -1)
        self.assertEqual(len(named("CONFIG_REQUEST", self.run_for(800))), 4)
        with self.assertRaises(Refused):
            self.display.request_config(ConfigRequestOp.READ, 7)
        self.assertEqual(named("CONFIG_REQUEST", self.run_for(200)), [])
        self.assertEqual([e.why for e in self.events], [Failure.NO_ANSWER])

        self.display.request_config(ConfigRequestOp.READ, 7)
        [(_, request)] = named("CONFIG_REQUEST", self.run_for(10))
        self.assertEqual(request["txn"], 2)

    def test_describe_needs_all_three_frames(self):
        self.display.request_config(ConfigRequestOp.DESCRIBE, 7)
        self.receive("CONFIG_RESPONSE", self.HEADER | {"op": 4, "max": 250})
        self.receive("CONFIG_RESPONSE", self.META)
        self.assertEqual(self.events, [])
        self.receive("CONFIG_RESPONSE", self.HEADER | {"op": 3, "min": 0})
        [answered] = self.events
        response = answered.response
        self.assertEqual(
            (response["decimals"], response["min"], response["max"]), (1, 0, 250)
        )

    def test_describe_error_is_a_single_frame(self):
        self.display.request_config(ConfigRequestOp.DESCRIBE, 7)
        self.receive("CONFIG_RESPONSE", self.META | {"status": 1})
        self.assertIsInstance(self.events[0], ConfigAnswered)

    def test_describe_error_in_any_frame_ends_it(self):
        self.display.request_config(ConfigRequestOp.DESCRIBE, 7)
        self.receive("CONFIG_RESPONSE", self.HEADER | {"op": 3, "min": 0})
        self.receive("CONFIG_RESPONSE", self.META)
        self.assertEqual(self.events, [])
        self.receive("CONFIG_RESPONSE", self.HEADER | {"op": 3, "min": 0, "status": 1})
        [answered] = self.events
        self.assertEqual(answered.response["status"], 1)
        self.assertEqual(named("CONFIG_REQUEST", self.run_for(500)), [])

    def test_another_ops_response_is_ignored(self):
        self.display.request_config(ConfigRequestOp.READ, 7)
        self.receive(
            "CONFIG_RESPONSE", self.HEADER | {"op": 1, "write_value": 1, "status": 1}
        )
        self.assertEqual(self.events, [])

    def test_txn_wraps_from_15_to_1(self):
        txns = []
        for _ in range(16):
            self.display.request_config(ConfigRequestOp.READ, 7)
            [(_, request)] = named("CONFIG_REQUEST", self.run_for(10))
            txns.append(request["txn"])
            self.receive(
                "CONFIG_RESPONSE",
                self.HEADER | {"op": 0, "txn": txns[-1], "read_value": 0},
            )
        self.assertEqual(txns, [*range(1, 16), 1])

    def test_unsolicited_store_failure_leaves_the_transaction_open(self):
        self.display.request_config(ConfigRequestOp.WRITE, 7, 1)
        self.receive(
            "CONFIG_RESPONSE",
            {"op": 1, "txn": 0, "param_id": 7, "status": 6, "write_value": 1},
        )
        self.assertEqual(self.events, [StoreFailed(7)])
        self.assertEqual(len(named("CONFIG_REQUEST", self.run_for(10))), 1)

    def test_only_a_write_can_fail_to_store(self):
        self.receive(
            "CONFIG_RESPONSE",
            {"op": 0, "txn": 0, "param_id": 7, "status": 6, "read_value": 1},
        )
        self.assertEqual(self.events, [])

    def test_a_value_that_does_not_fit_starts_nothing(self):
        for param_id, value in ((65536, 1), (7, 2**31)):
            with self.assertRaises(EncodeError):
                self.display.request_config(ConfigRequestOp.WRITE, param_id, value)
        self.assertEqual(named("CONFIG_REQUEST", self.run_for(10)), [])


class TelemetryTest(DisplayTest):
    def test_fields_blank_after_three_periods(self):
        self.receive("LIVE", LIVE)
        self.receive("STATE", STATE)
        self.assertEqual(self.display.telemetry("LIVE", 150), LIVE)
        self.assertEqual(self.display.telemetry("LIVE", 151), {})
        self.assertEqual(self.display.telemetry("STATE", 1500), STATE)
        self.assertEqual(self.display.telemetry("STATE", 1501), {})

    def test_counters_go_stale_per_page(self):
        self.receive("COUNTERS", {"counter": 0, "boot_id": 1, "distance_m": 5})
        self.now_ms = 1000
        self.receive("COUNTERS", {"counter": 1, "boot_id": 1, "energy_drawn_mwh": 6})
        fresh = self.display.telemetry("COUNTERS", 3001)
        self.assertNotIn("distance_m", fresh)
        self.assertEqual(fresh["energy_drawn_mwh"], 6)

    def test_info_never_goes_stale(self):
        self.receive("INFO", INFO_0)
        self.assertEqual(self.display.telemetry("INFO", 10**6), INFO_0)

    def test_a_bad_frame_is_reported_and_changes_nothing(self):
        live = protocol.DATABASE.get_message_by_name("LIVE").frame_id
        self.receive("LIVE", LIVE)
        self.display.receive(live, bytes.fromhex("993a000000000000"), 100)
        self.assertEqual([type(e) for e in self.events], [BadFrame])
        self.assertEqual(self.display.telemetry("LIVE", 150), LIVE)
        self.assertEqual(self.display.telemetry("LIVE", 200), {})
        self.display.poll(1000)
        self.assertIn(EscLost(), self.events)

    def test_other_nodes_frames_are_ignored(self):
        self.receive("HEARTBEAT", {
            "proto_major": 9, "proto_minor": 0, "seq": 0, "esc_boot_id": 7,
        })  # fmt: skip
        self.display.receive(0x00000901, bytes(8), 0)  # a VESC packet
        self.display.poll(1000)
        self.assertEqual(self.events, [])


if __name__ == "__main__":
    unittest.main()
