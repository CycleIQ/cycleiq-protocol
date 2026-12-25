"""Checks vectors/vectors.json against the DBC, and what the vectors cover."""

import sys
import unittest
from dataclasses import replace
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "python"))

import cycleiq_protocol as protocol  # noqa: E402
from cycleiq_protocol import vectors  # noqa: E402

VECTORS = vectors.load()
ACCEPTED = [vector for vector in VECTORS if vector.fields is not None]
REJECTED = [vector for vector in VECTORS if vector.fields is None]
MESSAGES = {message.frame_id: message for message in protocol.DATABASE.messages}


def pages(message):
    """The message's pages, or [None] if it isn't multiplexed."""
    return sorted(
        {page for signal in message.signals for page in signal.multiplexer_ids or []}
    ) or [None]


def signals_on(message, page):
    return [s for s in message.signals if page in (s.multiplexer_ids or [page])]


def raw_value(signal, data):
    value = int.from_bytes(data, "little") >> signal.start & ((1 << signal.length) - 1)
    if signal.is_signed and value >> (signal.length - 1):
        value -= 1 << signal.length
    return value


def na_value(message, signal):
    return protocol.NA_VALUES.get((message.name, signal.name))


def has_invalid_values(message, signal):
    representable = 1 << signal.length
    in_range = signal.maximum - signal.minimum + 1
    na = na_value(message, signal)
    na_outside_range = na is not None and not signal.minimum <= na <= signal.maximum
    return in_range + na_outside_range < representable


def invalid_signals(vector):
    """The (message, signal) names whose value makes this 8-byte frame invalid."""
    message = MESSAGES[vector.frame_id]
    selector = next((s for s in message.signals if s.is_multiplexer), None)
    page = raw_value(selector, vector.data) if selector else None
    return [
        (message.name, signal.name)
        for signal in signals_on(message, page)
        if not signal.minimum <= raw_value(signal, vector.data) <= signal.maximum
        and raw_value(signal, vector.data) != na_value(message, signal)
    ]


class VectorsTest(unittest.TestCase):
    def test_every_vector_agrees_with_the_dbc(self):
        for vector in VECTORS:
            with self.subTest(vector.name):
                self.assertIsNone(vectors.disagreement(vector))

    def test_every_page_has_a_vector_with_every_field_set(self):
        for message in MESSAGES.values():
            for page in pages(message):
                signals = signals_on(message, page)
                names = {signal.name for signal in signals}
                # A selector is 0 on page 0.
                settable = [s.name for s in signals if not s.is_multiplexer]
                with self.subTest(message.name, page=page):
                    self.assertTrue(
                        any(
                            vector.frame_id == message.frame_id
                            and vector.fields.keys() == names
                            and all(vector.fields[name] for name in settable)
                            for vector in ACCEPTED
                        )
                    )

    def test_every_na_value_has_a_vector(self):
        covered = {
            (MESSAGES[vector.frame_id].name, name)
            for vector in ACCEPTED
            for name, value in vector.fields.items()
            if value is None
        }
        self.assertEqual(covered, set(protocol.NA_VALUES))

    def test_every_limited_signal_has_a_reject_vector(self):
        covered = set()
        for vector in REJECTED:
            if vector.frame_id in MESSAGES and len(vector.data) == 8:
                with self.subTest(vector.name):
                    # A second invalid value would hide a missing range check.
                    invalid = invalid_signals(vector)
                    self.assertEqual(len(invalid), 1, invalid)
                    covered.update(invalid)
        limited = {
            (message.name, signal.name)
            for message in MESSAGES.values()
            for signal in message.signals
            if has_invalid_values(message, signal)
        }
        self.assertEqual(covered, limited)

    def test_wrong_lengths_and_ids_are_the_only_fault(self):
        valid = {(vector.frame_id, vector.data) for vector in ACCEPTED}
        truncated = {
            (frame_id, data[:length]) for frame_id, data in valid for length in range(8)
        }
        one_id_bit_off = {
            (frame_id ^ 1 << bit, data) for frame_id, data in valid for bit in range(29)
        }
        short = [v for v in REJECTED if len(v.data) < 8]
        wrong_id = [v for v in REJECTED if v.frame_id not in MESSAGES]
        for rejected, expected, message in (
            (short, truncated, "not an accept vector cut short"),
            (wrong_id, one_id_bit_off, "not an accept vector with one ID bit flipped"),
        ):
            self.assertTrue(rejected)
            for vector in rejected:
                with self.subTest(vector.name):
                    frame = (vector.frame_id, vector.data)
                    self.assertTrue(frame in expected, message)

    def test_some_vector_sets_reserved_bits(self):
        self.assertTrue(
            any(
                protocol.encode(MESSAGES[vector.frame_id].name, vector.fields)
                != vector.data
                for vector in ACCEPTED
            )
        )


class DisagreementTest(unittest.TestCase):
    THERMALS = vectors.Vector(
        "thermals",
        0x03C16B14,
        bytes.fromhex("55fb 0000 0000 0000"),
        {"motor_c": 85, "fet_c": -5},
    )

    def test_agrees(self):
        self.assertIsNone(vectors.disagreement(self.THERMALS))

    def test_broken_vectors_are_caught(self):
        for why, change in {
            "wrong value": {"fields": {"motor_c": 84, "fet_c": -5}},
            "NA instead of a value": {"fields": {"motor_c": None, "fet_c": -5}},
            "missing field": {"fields": {"motor_c": 85}},
            "unknown field": {"fields": {"motor_c": 85, "fet_c": -5, "gear": 1}},
            "not an integer": {"fields": {"motor_c": 85.0, "fet_c": -5}},
            "byte out of range": {"data": bytes.fromhex("d7fb 0000 0000 0000")},
            "7 bytes": {"data": bytes.fromhex("55fb 0000 0000 00")},
            "another message's ID": {"frame_id": 0x03C16B13},
            "no message's ID": {"frame_id": 0x03C16B94},
            "valid frame marked reject": {"fields": None},
        }.items():
            with self.subTest(why):
                broken = replace(self.THERMALS, **change)
                self.assertIsNotNone(vectors.disagreement(broken))


if __name__ == "__main__":
    unittest.main()
