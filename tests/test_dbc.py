"""Checks dbc/cycleiq.dbc and the Python codec against docs/spec.md.

The expected numbers are written out here on purpose: they are what the spec
says, so an accidental DBC edit fails even after regenerating gen/.
"""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "python"))

import cycleiq_protocol as protocol  # noqa: E402
from cantools.database import DecodeError, EncodeError  # noqa: E402

DISPLAY = ("DISPLAY", 0x6A)
ESC = ("ESC", 0x6B)

# name: (priority, sender, message number, period in ms)
MESSAGES = {
    "HEARTBEAT": (0, DISPLAY, 0x01, 100),
    "OFF": (0, DISPLAY, 0x02, None),
    "COMMAND": (0, DISPLAY, 0x03, None),
    "WALK": (0, DISPLAY, 0x04, 100),
    "CONFIG_REQUEST": (4, DISPLAY, 0x30, None),
    "STATE": (1, ESC, 0x10, 500),
    "LIVE": (2, ESC, 0x11, 50),
    "RIDER": (3, ESC, 0x12, 100),
    "BATTERY": (3, ESC, 0x13, 1000),
    "THERMALS": (3, ESC, 0x14, 1000),
    "COUNTERS": (3, ESC, 0x15, 1000),
    "INFO": (3, ESC, 0x16, None),
    "CONFIG_RESPONSE": (4, ESC, 0x31, None),
    "TUNING_LOG": (6, ESC, 0x40, 20),
}

NA_VALUES = {
    ("LIVE", "speed_ckph"): 0xFFFF,
    ("RIDER", "cadence_rpm"): 0xFF,
    ("RIDER", "torque_dnm"): 0xFFFF,
    ("RIDER", "rider_power_w"): 0xFFFF,
    ("BATTERY", "soc_pct"): 0xFF,
    ("THERMALS", "motor_c"): -128,
    ("THERMALS", "fet_c"): -128,
    ("TUNING_LOG", "cadence_rpm"): 0xFF,
    ("TUNING_LOG", "torque_dnm"): 0xFFFF,
    ("TUNING_LOG", "speed_ckph"): 0xFFFF,
}

LIMIT_REASONS = {
    "NONE": 0, "SPEED_LIMIT": 1, "BATTERY_LIMIT": 2, "MOTOR_THERMAL": 3,
    "FET_THERMAL": 4, "LOW_VOLTAGE": 5, "STALL": 6, "TRACTION": 7,
    "WHEEL_SENSOR_LOST": 8, "MOTOR_TEMP_UNKNOWN": 9,
}  # fmt: skip

# Every signal with named values other than NA.
SIGNAL_ENUMS = {
    ("COMMAND", "cmd"): {
        "GEAR_UP": 1, "GEAR_DOWN": 2, "SET_MODE": 3, "SET_RIDE_MODE": 4,
        "SYNC": 5,
    },
    ("STATE", "cmd_result"): {
        "NONE": 0, "APPLIED": 1, "AT_LIMIT": 2, "UNAVAILABLE": 3,
        "OUTSIDE_WINDOW": 4, "NOT_READY": 5, "INVALID": 6,
    },
    ("STATE", "mode"): {"PAS": 0, "TORQUE": 1, "HYBRID": 2},
    ("STATE", "ride_mode"): {"NORMAL": 0, "MOUNTAIN": 1},
    ("STATE", "power_state"): {
        "BOOT": 0, "SELFTEST": 1, "READY": 2, "HOLD": 3, "DEGRADED": 4,
        "FAULT": 5,
    },
    ("STATE", "limit_reason"): LIMIT_REASONS,
    ("TUNING_LOG", "limit_reason"): LIMIT_REASONS,
    ("INFO", "hw_variant"): {
        "UNKNOWN": 0, "CYCLEIQ_MINI": 1, "CYCLEIQ_75_100": 2,
    },
    ("OFF", "reason"): {"RIDER": 0, "DISPLAY_AUTO_OFF": 1},
    ("CONFIG_REQUEST", "op"): {"READ": 0, "WRITE": 1, "DESCRIBE": 2},
    ("CONFIG_RESPONSE", "op"): {
        "READ": 0, "WRITE": 1, "DESC_META": 2, "DESC_MIN": 3, "DESC_MAX": 4,
    },
    ("CONFIG_RESPONSE", "status"): {
        "OK": 0, "UNKNOWN_ID": 1, "NOT_WRITABLE": 2, "OUT_OF_RANGE": 3,
        "NOT_NOW": 4, "BUSY": 5, "STORE_FAILED": 6, "BAD_REQUEST": 7,
    },
    ("CONFIG_RESPONSE", "kind"): {"INTEGER": 0, "ENUM": 1, "BOOL": 2},
    ("CONFIG_RESPONSE", "unit"): {
        "NONE": 0, "MM": 1, "KM_H": 2, "A": 3, "AH": 4, "V": 5, "PERCENT": 6,
        "S": 7, "RPM": 8, "NM": 9, "W": 10,
    },
    ("TUNING_LOG", "bound"): {"PHASE_TARGET": 0, "BATTERY_LIMIT": 1},
}  # fmt: skip

PYTHON_ENUMS = {
    protocol.Command: ("COMMAND", "cmd"),
    protocol.CommandResult: ("STATE", "cmd_result"),
    protocol.AssistMode: ("STATE", "mode"),
    protocol.RideMode: ("STATE", "ride_mode"),
    protocol.PowerState: ("STATE", "power_state"),
    protocol.LimitReason: ("STATE", "limit_reason"),
    protocol.HardwareVariant: ("INFO", "hw_variant"),
    protocol.OffReason: ("OFF", "reason"),
    protocol.ConfigRequestOp: ("CONFIG_REQUEST", "op"),
    protocol.ConfigResponseOp: ("CONFIG_RESPONSE", "op"),
    protocol.ConfigStatus: ("CONFIG_RESPONSE", "status"),
    protocol.ConfigKind: ("CONFIG_RESPONSE", "kind"),
    protocol.ConfigUnit: ("CONFIG_RESPONSE", "unit"),
    protocol.TuningBound: ("TUNING_LOG", "bound"),
}

PYTHON_FLAGS = {
    protocol.Fault: {
        "OUTPUT_NOT_FINITE": 1 << 0, "INPUT_FAULT": 1 << 1,
        "SENSOR_FAULT": 1 << 2, "STUCK_TORQUE": 1 << 3, "HALL_FAULT": 1 << 4,
        "VESC_FAULT": 1 << 5,
    },
    protocol.Capability: {
        "CONFIG_CHANNEL": 1 << 0, "TUNING_LOG": 1 << 1, "BRAKE_INPUT": 1 << 2,
        "THROTTLE": 1 << 3, "CADENCE_SENSOR": 1 << 4, "TORQUE_SENSOR": 1 << 5,
        "WHEEL_SPEED_SENSOR": 1 << 6,
    },
    protocol.ConfigFlag: {"APPLIES_AT_OFF_ON": 1 << 0, "STANDSTILL_ONLY": 1 << 1},
    protocol.TuningFlag: {"PEDALLING": 1 << 0, "BRAKE": 1 << 1, "WALK_ACTIVE": 1 << 2},
}  # fmt: skip


def members(enum_class):
    return {member.name: member.value for member in enum_class}


class DbcTest(unittest.TestCase):
    def test_messages(self):
        actual = {
            message.name: (message.frame_id, message.senders, message.cycle_time)
            for message in protocol.DATABASE.messages
        }
        expected = {
            name: (
                (priority << 24) | (0xC1 << 16) | (source << 8) | number,
                [sender],
                period_ms,
            )
            for name, (priority, (sender, source), number, period_ms)
            in MESSAGES.items()
        }
        self.assertEqual(actual, expected)

    def test_every_frame_is_extended_with_dlc_8(self):
        for message in protocol.DATABASE.messages:
            with self.subTest(message.name):
                self.assertTrue(message.is_extended_frame)
                self.assertEqual(message.length, 8)

    def test_signals_are_little_endian_raw_integers_with_a_range(self):
        for message in protocol.DATABASE.messages:
            for signal in message.signals:
                with self.subTest(f"{message.name}.{signal.name}"):
                    self.assertEqual(signal.byte_order, "little_endian")
                    self.assertEqual((signal.scale, signal.offset), (1, 0))
                    self.assertFalse(signal.is_float)
                    self.assertIsNotNone(signal.minimum)
                    self.assertIsNotNone(signal.maximum)

    def test_na_values(self):
        self.assertEqual(protocol.NA_VALUES, NA_VALUES)

    def test_signal_enums(self):
        actual = {
            (message.name, signal.name): {
                str(label): raw for raw, label in signal.choices.items()
            }
            for message in protocol.DATABASE.messages
            for signal in message.signals
            if signal.choices and (message.name, signal.name) not in NA_VALUES
        }
        self.assertEqual(actual, SIGNAL_ENUMS)

    def test_python_enums(self):
        for enum_class, signal in PYTHON_ENUMS.items():
            with self.subTest(enum_class.__name__):
                self.assertEqual(members(enum_class), SIGNAL_ENUMS[signal])

    def test_python_flags(self):
        for flag_class, expected in PYTHON_FLAGS.items():
            with self.subTest(flag_class.__name__):
                self.assertEqual(members(flag_class), expected)


class CodecTest(unittest.TestCase):
    LIVE = {
        "speed_ckph": 2530,
        "power_w": -300,
        "battery_current_da": 123,
        "motor_current_da": 200,
    }
    LIVE_DATA = bytes.fromhex("e209 d4fe 7b00 c800")

    def test_round_trip(self):
        self.assertEqual(protocol.encode("LIVE", self.LIVE), self.LIVE_DATA)
        self.assertEqual(protocol.decode("LIVE", self.LIVE_DATA), self.LIVE)

    def test_not_available_is_none(self):
        thermals = {"motor_c": None, "fet_c": -40}
        data = bytes.fromhex("80d8 0000 0000 0000")
        self.assertEqual(protocol.encode("THERMALS", thermals), data)
        self.assertEqual(protocol.decode("THERMALS", data), thermals)

    def test_page_has_only_its_own_fields(self):
        request = {"op": 1, "txn": 15, "param_id": 0x1234, "value": -2}
        data = bytes.fromhex("f1 3412 feffffff 00")
        self.assertEqual(protocol.encode("CONFIG_REQUEST", request), data)
        self.assertEqual(protocol.decode("CONFIG_REQUEST", data), request)
        with self.assertRaises(EncodeError):
            protocol.encode("CONFIG_REQUEST", request | {"op": 0})

    def test_reserved_bits_are_ignored(self):
        data = bytes.fromhex("07 ffffffffffffff")
        self.assertEqual(protocol.decode("WALK", data), {"counter": 7})

    def test_encode_rejects_bad_fields(self):
        missing = {k: v for k, v in self.LIVE.items() if k != "power_w"}
        for why, fields in {
            "above range": self.LIVE | {"speed_ckph": 15001},
            "below range": self.LIVE | {"power_w": -32769},
            "raw NA value": self.LIVE | {"speed_ckph": 0xFFFF},
            "no NA value": self.LIVE | {"power_w": None},
            "not an integer": self.LIVE | {"power_w": 1.5},
            "missing": missing,
            "unknown": self.LIVE | {"gear": 1},
        }.items():
            with self.subTest(why), self.assertRaises(EncodeError):
                protocol.encode("LIVE", fields)

    def test_raw_na_value_is_rejected_where_the_range_is_open(self):
        page = {
            "page": 0, "sample": 0, "cadence_rpm": 0xFF, "torque_dnm": 0,
            "speed_ckph": 0, "flags": 0,
        }  # fmt: skip
        with self.assertRaises(EncodeError):
            protocol.encode("TUNING_LOG", page)

    def test_decode_rejects_bad_frames(self):
        for why, name, data in (
            ("speed 15001", "LIVE", "993a 0000 0000 0000"),
            ("command seq 0", "COMMAND", "00 01 000000000000"),
            ("unknown ride mode", "STATE", "2102 000000000000"),
            ("unknown page", "INFO", "03 00000000000000"),
            ("7 bytes", "LIVE", "0000 0000 0000 00"),
            ("9 bytes", "LIVE", "0000 0000 0000 0000 00"),
        ):
            with self.subTest(why), self.assertRaises(DecodeError):
                protocol.decode(name, bytes.fromhex(data))


if __name__ == "__main__":
    unittest.main()
