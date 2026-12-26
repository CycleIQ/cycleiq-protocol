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
