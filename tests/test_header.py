"""Checks the constants in include/cycleiq_protocol.h against the DBC.

The enums are compared with the Python package's, which it takes from the DBC.
"""

import re
import sys
import unittest
from enum import IntEnum, IntFlag
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "python"))

import cycleiq_protocol as protocol  # noqa: E402
from cycleiq_protocol import display  # noqa: E402

HEADER = ROOT / "include" / "cycleiq_protocol.h"

# "#define CYCLEIQ_NAME 1u", "#define CYCLEIQ_NAME (1u << 1)" or, in a C enum,
# "CYCLEIQ_NAME = 1u,".
CONSTANT = re.compile(
    r"^(?:#define CYCLEIQ_(?P<define>\w+) |  CYCLEIQ_(?P<member>\w+) = )"
    r"(?:(?P<value>0x[0-9A-F]+|\d+)u|\(1u << (?P<bit>\d+)\))(?!\w)",
    re.MULTILINE,
)

# CYCLEIQ_<prefix>* constants that name a multiplexed message's pages.
PAGE_PREFIXES = {
    "COUNTER_": "COUNTERS",
    "INFO_PAGE_": "INFO",
    "TUNING_LOG_PAGE_": "TUNING_LOG",
}

# CYCLEIQ_<prefix>* constants that aren't from the DBC's enums or pages.
OTHER_PREFIXES = ("PROTOCOL_", "NODE_", "PRIO_", "MSG_", "CAN_")


def constant_prefix(enum_class):
    """CommandResult -> COMMAND_RESULT_"""
    return re.sub(r"(?<!^)(?=[A-Z])", "_", enum_class.__name__).upper() + "_"


ENUMS = {
    constant_prefix(value): value
    for value in vars(protocol).values()
    if isinstance(value, type)
    and issubclass(value, (IntEnum, IntFlag))
    and value.__module__ == protocol.__name__
}


def header_constants():
    """{prefix: {name: value}} and the names of the C enum members."""
    # Longest first: COMMAND_RESULT_NONE isn't a COMMAND_.
    prefixes = sorted([*ENUMS, *PAGE_PREFIXES, *OTHER_PREFIXES], key=len, reverse=True)
    constants = {prefix: {} for prefix in prefixes}
    enum_members = set()
    for match in CONSTANT.finditer(HEADER.read_text()):
        name = match["define"] or match["member"]
        prefix = next((p for p in prefixes if name.startswith(p)), None)
        if prefix is None:
            raise AssertionError(f"CYCLEIQ_{name} is in no DBC enum")
        constants[prefix][name.removeprefix(prefix)] = (
            1 << int(match["bit"]) if match["bit"] else int(match["value"], 0)
        )
        if match["member"]:
            enum_members.add(prefix)
    return constants, enum_members


class HeaderTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.constants, cls.c_enums = header_constants()

    def test_enums_match_the_dbc(self):
        self.assertEqual(len(ENUMS), 18)
        for prefix, enum_class in ENUMS.items():
            with self.subTest(enum_class.__name__):
                expected = {member.name: member.value for member in enum_class}
                self.assertEqual(self.constants[prefix], expected)

    def test_only_closed_enums_are_c_enums(self):
        closed = {
            "RIDE_MODE_",
            "POWER_STATE_",
            "CONFIG_REQUEST_OP_",
            "CONFIG_RESPONSE_OP_",
            "CONFIG_KIND_",
        }
        self.assertEqual(self.c_enums, closed | {"MSG_"})

    def test_every_page_has_a_constant(self):
        for prefix, message_name in PAGE_PREFIXES.items():
            with self.subTest(message_name):
                message = protocol.DATABASE.get_message_by_name(message_name)
                (selector,) = (s for s in message.signals if s.is_multiplexer)
                pages = {
                    page
                    for signal in message.signals
                    for page in signal.multiplexer_ids or []
                }
                self.assertEqual(sorted(self.constants[prefix].values()), sorted(pages))
                self.assertEqual(selector.maximum, max(pages))

    def test_every_message_has_its_number(self):
        expected = {
            message.name: message.frame_id & 0xFF
            for message in protocol.DATABASE.messages
        }
        self.assertEqual(self.constants["MSG_"], {"UNKNOWN": 0} | expected)

    def test_protocol_version_matches_the_python_display(self):
        self.assertEqual(
            self.constants["PROTOCOL_"],
            {"MAJOR": display.PROTOCOL_MAJOR, "MINOR": display.PROTOCOL_MINOR},
        )


if __name__ == "__main__":
    unittest.main()
