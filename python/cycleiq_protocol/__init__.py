"""Protocol v1 codec for tools and tests: the DBC, loaded with cantools.

    import cycleiq_protocol as protocol

    data = protocol.encode("RIDER", {"cadence_rpm": 80, "torque_dnm": None, ...})
    fields = protocol.decode("RIDER", data)

Fields are raw integers under the DBC's signal names, and None is "not
available". Like the C readers, encode() and decode() reject values outside
the DBC's ranges and ignore reserved bits. Frame IDs, periods and units are on
DATABASE's messages and signals.
"""

from collections.abc import Mapping
from enum import IntEnum, IntFlag
from pathlib import Path

import cantools
from cantools.database import DecodeError, EncodeError
from cantools.database.can import Signal

DBC_PATH = Path(__file__).resolve().parents[2] / "dbc" / "cycleiq.dbc"
DATABASE = cantools.database.load_file(DBC_PATH, strict=True)

FRAME_LENGTH = 8

# The DBC marks a signal's not-available value with this label.
_NA_LABEL = "NA"

# (message, signal) -> the raw value that means "not available".
NA_VALUES: dict[tuple[str, str], int] = {
    (message.name, signal.name): raw
    for message in DATABASE.messages
    for signal in message.signals
    for raw, label in (signal.choices or {}).items()
    if str(label) == _NA_LABEL
}


def encode(message_name: str, fields: Mapping[str, int | None]) -> bytes:
    """Encode exactly the fields of a message (or of its selected page).

    Raises EncodeError if a field is missing, unknown or out of range.
    """
    message = DATABASE.get_message_by_name(message_name)
    raw_fields = {
        name: NA_VALUES.get((message_name, name)) if value is None else value
        for name, value in fields.items()
    }
    message.assert_signals_encodable(
        raw_fields, scaling=False, assert_values_valid=False
    )
    for name, value in fields.items():
        if value is not None and not _is_available_value(
            message_name, message.get_signal_by_name(name), value
        ):
            raise EncodeError(f"{message_name}.{name}: {value!r} is out of range")
    # Not strict: the NA values lie outside the ranges checked above.
    return message.encode(raw_fields, scaling=False, strict=False)


def decode(message_name: str, data: bytes) -> dict[str, int | None]:
    """Decode a frame's payload into the fields of its message (and page).

    Raises DecodeError if the length, the page or any value is invalid.
    """
    if len(data) != FRAME_LENGTH:
        raise DecodeError(f"{message_name}: {len(data)} bytes, not {FRAME_LENGTH}")
    message = DATABASE.get_message_by_name(message_name)
    fields = message.decode(data, decode_choices=False, scaling=False)
    for name, value in fields.items():
        if value == NA_VALUES.get((message_name, name)):
            fields[name] = None
        elif not _is_available_value(
            message_name, message.get_signal_by_name(name), value
        ):
            raise DecodeError(f"{message_name}.{name}: {value} is out of range")
    return fields


def _is_available_value(message_name: str, signal: Signal, value: int) -> bool:
    return (
        isinstance(value, int)
        and signal.minimum <= value <= signal.maximum
        and value != NA_VALUES.get((message_name, signal.name))
    )


def _enum(name: str, message_name: str, signal_name: str) -> type[IntEnum]:
    message = DATABASE.get_message_by_name(message_name)
    choices = message.get_signal_by_name(signal_name).choices
    return IntEnum(
        name,
        {str(label): raw for raw, label in sorted(choices.items())},
        module=__name__,
    )


def _flags(name: str, bit_table: str) -> type[IntFlag]:
    bits = DATABASE.dbc.value_tables[bit_table]
    return IntFlag(
        name,
        {str(label): 1 << bit for bit, label in sorted(bits.items())},
        module=__name__,
    )


Command = _enum("Command", "COMMAND", "cmd")
CommandResult = _enum("CommandResult", "STATE", "cmd_result")
AssistMode = _enum("AssistMode", "STATE", "mode")
RideMode = _enum("RideMode", "STATE", "ride_mode")
PowerState = _enum("PowerState", "STATE", "power_state")
LimitReason = _enum("LimitReason", "STATE", "limit_reason")
HardwareVariant = _enum("HardwareVariant", "INFO", "hw_variant")
OffReason = _enum("OffReason", "OFF", "reason")
ConfigRequestOp = _enum("ConfigRequestOp", "CONFIG_REQUEST", "op")
ConfigResponseOp = _enum("ConfigResponseOp", "CONFIG_RESPONSE", "op")
ConfigStatus = _enum("ConfigStatus", "CONFIG_RESPONSE", "status")
ConfigKind = _enum("ConfigKind", "CONFIG_RESPONSE", "kind")
ConfigUnit = _enum("ConfigUnit", "CONFIG_RESPONSE", "unit")
TuningBound = _enum("TuningBound", "TUNING_LOG", "bound")

Fault = _flags("Fault", "FaultBit")
Capability = _flags("Capability", "CapabilityBit")
ConfigFlag = _flags("ConfigFlag", "ConfigFlagBit")
TuningFlag = _flags("TuningFlag", "TuningFlagBit")
