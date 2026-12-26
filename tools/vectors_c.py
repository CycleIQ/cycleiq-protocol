"""Renders the conformance vectors as C: vectors/cycleiq_vectors.{h,c}.

tools/regen.py writes them. The C calls only the library's public API, whose
struct and function names follow from the DBC: message LIVE has cycleiq_live_t,
cycleiq_read_live() and cycleiq_build_live(), and a signal with an NA value has
a <signal>_valid next to it.
"""

from collections.abc import Sequence
from string import Template

import cycleiq_protocol as protocol
from cantools.database.can import Message, Signal
from cycleiq_protocol.vectors import Vector

HEADER = """\
/* Generated from vectors/vectors.json by tools/regen.py. Do not edit. */

#ifndef CYCLEIQ_VECTORS_H
#define CYCLEIQ_VECTORS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Checks the library, as compiled into this program, against the conformance
 * vectors. For host tests: compile cycleiq_vectors.c into them, not into
 * firmware.
 *
 * Returns the number of failing vectors, 0 if the library conforms. Calls
 * report() once for each, with the vector's name and the first thing that is
 * wrong. */
int cycleiq_vectors_run(void (*report)(const char *name, const char *why));

#ifdef __cplusplus
}
#endif

#endif
"""

SOURCE_START = """\
/* Generated from vectors/vectors.json by tools/regen.py. Do not edit. */

#include "cycleiq_vectors.h"

#include <stddef.h>
#include <string.h>

#include "cycleiq_protocol.h"

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

static bool same_frame(const cycleiq_frame_t *a, const cycleiq_frame_t *b) {
  return a->id == b->id && a->len == b->len &&
         memcmp(a->data, b->data, sizeof(a->data)) == 0;
}
"""

# The reader runs on a struct filled with 0s and on one filled with 1s, so that
# a field it forgets to set is wrong in at least one of them.
ACCEPT_SECTION = Template("""\

/* $MESSAGE */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_${message}_t expected;
} ${message}_vector_t;

static const ${message}_vector_t ${message}_vectors[] = {
$vectors};

static const char *check_$message(const ${message}_vector_t *vector) {
  const cycleiq_${message}_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_${message}_t got;
    memset(&got, fill, sizeof(got));
$remember_before    if (!cycleiq_read_$message(&vector->received, &got)) {
      return "cycleiq_read_$message() rejects it";
    }
$comparisons  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_$message(&built, expected)) {
    return "cycleiq_build_$message() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_$message() builds another frame";
  }
  return NULL;
}
""")

# On a multiplexed message, a reader leaves the other pages' fields alone.
REMEMBER_BEFORE = Template("    const cycleiq_${message}_t before = got;\n")

COMPARISON = Template("""\
    if (got.$field != $expected) {
      return "cycleiq_read_$message() gets $field wrong";
    }
""")

REJECT_SECTION = Template("""\

/* Frames that every reader must reject */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
} reject_vector_t;

static const reject_vector_t reject_vectors[] = {
$vectors};

static const char *check_reject(const reject_vector_t *vector) {
$readers  return NULL;
}
""")

REJECTING_READER = Template("""\
  cycleiq_${message}_t $message;
  if (cycleiq_read_$message(&vector->received, &$message)) {
    return "cycleiq_read_$message() accepts it";
  }
""")

RUNNER = Template("""\

/* Returns 1 for a failing vector, 0 for one that passes (why is NULL). */
static int count_failure(void (*report)(const char *name, const char *why),
                         const char *name, const char *why) {
  if (why == NULL) {
    return 0;
  }
  report(name, why);
  return 1;
}

int cycleiq_vectors_run(void (*report)(const char *name, const char *why)) {
  int failures = 0;
$loops  return failures;
}
""")

LOOP = Template("""\
  for (size_t i = 0; i < COUNT_OF(${table}_vectors); i++) {
    failures += count_failure(report, ${table}_vectors[i].name,
                              check_$table(&${table}_vectors[i]));
  }
""")


def source(vectors: Sequence[Vector]) -> str:
    """cycleiq_vectors.c, for vectors that agree with the DBC."""
    messages = protocol.DATABASE.messages
    tables = [message.name.lower() for message in messages] + ["reject"]
    return "".join(
        [
            SOURCE_START,
            *(
                _accept_section(
                    message,
                    [
                        vector
                        for vector in vectors
                        if vector.fields is not None
                        and vector.frame_id == message.frame_id
                    ],
                )
                for message in messages
            ),
            _reject_section([v for v in vectors if v.fields is None]),
            RUNNER.substitute(
                loops="".join(LOOP.substitute(table=table) for table in tables)
            ),
        ]
    )


def _accept_section(message: Message, vectors: Sequence[Vector]) -> str:
    name = message.name.lower()
    remember_before = ""
    if message.is_multiplexed():
        remember_before = REMEMBER_BEFORE.substitute(message=name)
    return ACCEPT_SECTION.substitute(
        MESSAGE=message.name,
        message=name,
        vectors="".join(_accept_entry(message, vector) for vector in vectors),
        remember_before=remember_before,
        comparisons="".join(
            COMPARISON.substitute(
                message=name, field=field, expected=_expected(message, signal, field)
            )
            for signal in message.signals
            for field in _struct_fields(message, signal)
        ),
    )


def _accept_entry(message: Message, vector: Vector) -> str:
    built = protocol.encode(message.name, vector.fields)
    values = "".join(
        f"            .{field} = {value},\n"
        for name, raw in vector.fields.items()
        for field, value in _initializers(message, message.get_signal_by_name(name), raw)
    )
    return (
        "    {\n"
        f'        .name = "{vector.name}",\n'
        f"        .received = {_frame(vector.frame_id, vector.data)},\n"
        f"        .built = {_frame(vector.frame_id, built)},\n"
        "        .expected = {\n"
        f"{values}"
        "        },\n"
        "    },\n"
    )


def _reject_section(vectors: Sequence[Vector]) -> str:
    return REJECT_SECTION.substitute(
        vectors="".join(
            "    {\n"
            f'        .name = "{vector.name}",\n'
            f"        .received = {_frame(vector.frame_id, vector.data)},\n"
            "    },\n"
            for vector in vectors
        ),
        readers="".join(
            REJECTING_READER.substitute(message=message.name.lower())
            for message in protocol.DATABASE.messages
        ),
    )


def _struct_fields(message: Message, signal: Signal) -> list[str]:
    """The signal's fields in the message's C struct."""
    if (message.name, signal.name) in protocol.NA_VALUES:
        return [f"{signal.name}_valid", signal.name]
    return [signal.name]


def _initializers(
    message: Message, signal: Signal, raw: int | None
) -> list[tuple[str, str]]:
    """The signal's struct fields with their C values; raw None is NA."""
    # A reader sets a field that is NA to 0.
    values = [_literal(signal, 0 if raw is None else raw)]
    if (message.name, signal.name) in protocol.NA_VALUES:
        values.insert(0, "false" if raw is None else "true")
    return list(zip(_struct_fields(message, signal), values, strict=True))


def _expected(message: Message, signal: Signal, field: str) -> str:
    """What the field must be once the reader has run, as a C expression."""
    if not signal.multiplexer_ids:
        return f"expected->{field}"
    selector = signal.multiplexer_signal
    on_page = " || ".join(
        f"expected->{selector} == {page}u" for page in signal.multiplexer_ids
    )
    return f"({on_page} ? expected->{field} : before.{field})"


def _literal(signal: Signal, raw: int) -> str:
    if signal.length == 1:
        return "true" if raw else "false"
    return str(raw) if signal.is_signed else f"{raw}u"


def _frame(frame_id: int, data: bytes) -> str:
    padded = data.ljust(protocol.FRAME_LENGTH, b"\0")
    listed = ", ".join(f"0x{byte:02X}" for byte in padded)
    return f"{{0x{frame_id:08X}u, {len(data)}u, {{{listed}}}}}"
