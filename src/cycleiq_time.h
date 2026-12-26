#ifndef CYCLEIQ_TIME_H
#define CYCLEIQ_TIME_H

/* Internal to src/. */

#include <stdbool.h>
#include <stdint.h>

/* Unsigned, so it stays right when now_ms wraps around. */
static inline bool cycleiq_elapsed(uint32_t since_ms, uint32_t now_ms,
                                   uint32_t duration_ms) {
  return now_ms - since_ms >= duration_ms;
}

#endif
