"""The conformance vectors (vectors/vectors.json), checked against the DBC."""

import json
from dataclasses import dataclass
from pathlib import Path

from cantools.database import DecodeError, EncodeError

from cycleiq_protocol import DATABASE, decode, encode

VECTORS_PATH = Path(__file__).resolve().parents[2] / "vectors" / "vectors.json"


@dataclass(frozen=True)
class Vector:
    name: str
    frame_id: int
    data: bytes
    # What the frame decodes to, or None if every reader must reject it.
    fields: dict[str, int | None] | None


def load(path: Path = VECTORS_PATH) -> list[Vector]:
    vectors = [_parse(entry) for entry in json.loads(path.read_text())["vectors"]]
    names = [vector.name for vector in vectors]
    if repeated := {name for name in names if names.count(name) > 1}:
        raise ValueError(f"vector names used twice: {sorted(repeated)}")
    return vectors


def _parse(entry: dict) -> Vector:
    if (entry["expect"], "fields" in entry) not in (
        ("accept", True),
        ("reject", False),
    ):
        raise ValueError(
            f"{entry['name']}: expect must be 'accept', with fields, "
            "or 'reject', without"
        )
    return Vector(
        entry["name"],
        int(entry["id"], 16),
        bytes.fromhex(entry["data"]),
        entry.get("fields"),
    )


def disagreement(vector: Vector) -> str | None:
    """How the vector and the DBC disagree, or None if they agree."""
    try:
        message = DATABASE.get_message_by_frame_id(vector.frame_id)
    except KeyError:
        return None if vector.fields is None else "the DBC has no message with this ID"

    try:
        decoded = decode(message.name, vector.data)
    except DecodeError as error:
        return None if vector.fields is None else f"doesn't decode: {error}"
    if vector.fields is None:
        return f"should be rejected, but decodes to {decoded}"
    if decoded != vector.fields:
        return f"decodes to {decoded}, not {vector.fields}"

    try:
        encoded = encode(message.name, vector.fields)
    except EncodeError as error:
        return f"doesn't encode: {error}"
    # Senders write 0 to the reserved bits that a vector may set.
    expected = _without_reserved_bits(message.name, vector)
    if encoded != expected:
        return f"encodes to {encoded.hex(' ')}, not {expected.hex(' ')}"
    return None


def _without_reserved_bits(message_name: str, vector: Vector) -> bytes:
    message = DATABASE.get_message_by_name(message_name)
    used_bits = 0
    for name in vector.fields:
        signal = message.get_signal_by_name(name)
        used_bits |= ((1 << signal.length) - 1) << signal.start
    data = int.from_bytes(vector.data, "little") & used_bits
    return data.to_bytes(len(vector.data), "little")
