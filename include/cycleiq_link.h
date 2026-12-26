#ifndef CYCLEIQ_LINK_H
#define CYCLEIQ_LINK_H

/* CycleIQ protocol v1: the timing both sides must agree on (docs/spec.md).
 *
 * Each helper is a struct the caller owns, set up by its init function. The
 * helpers send nothing and have no clock: now_ms is a millisecond counter that
 * may wrap around but must not go backwards from one call to the next. Call a
 * helper at least once every few days, or a silence as long as the counter's
 * whole range (49 days) would look like a short one. Struct pointers must not
 * be NULL. The fields are private to the helper. */

#include <stdbool.h>
#include <stdint.h>

#include "cycleiq_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Display: which telemetry is fresh, and whether the ESC is there. */

/* One per message whose freshness is tracked, and per page of counters and
 * info. */
#define CYCLEIQ_FRESH_SLOTS 13u

typedef struct {
  bool received[CYCLEIQ_FRESH_SLOTS]; /* and not stale since */
  uint32_t received_ms[CYCLEIQ_FRESH_SLOTS];
  uint16_t boot_id;
  bool esc_lost;
  uint32_t esc_frame_ms;
} cycleiq_fresh_t;

/* At power-on: nothing is fresh, and the ESC has 1 s to send its first frame.
 */
void cycleiq_fresh_init(cycleiq_fresh_t *fresh, uint32_t now_ms);

/* Hand in every received frame. Only the ESC's frames that their reader accepts
 * count. True if the frame has a new boot id, the first one included: the ESC
 * restarted, so everything received before it is no longer fresh, info
 * included. */
bool cycleiq_fresh_receive(cycleiq_fresh_t *fresh, const cycleiq_frame_t *frame,
                           uint32_t now_ms);

/* Whether the message's last values may still be shown. Counters and info are
 * fresh only if every page is; info doesn't go stale by itself. False for
 * messages without a stale time. */
bool cycleiq_fresh_ok(cycleiq_fresh_t *fresh, cycleiq_msg_t msg,
                      uint32_t now_ms);

/* The same for one page: a CYCLEIQ_COUNTER_* or a CYCLEIQ_INFO_PAGE_*. */
bool cycleiq_fresh_page_ok(cycleiq_fresh_t *fresh, cycleiq_msg_t msg,
                           uint8_t page, uint32_t now_ms);

/* True after 1 s without any ESC frame, until the next one. Nothing is fresh
 * then, and info has to be received again. */
bool cycleiq_esc_lost(cycleiq_fresh_t *fresh, uint32_t now_ms);

/* The ESC boot id last seen, for the heartbeat; 0 = none. */
uint16_t cycleiq_fresh_boot_id(const cycleiq_fresh_t *fresh);

/* ESC: whether the display is there, and whether it asks for walk. */

/* A counter proves that its sender is alive only by changing: a stuck
 * transmitter repeats one value. */
typedef struct {
  bool seen;
  uint8_t last;
  bool alive;
  uint32_t alive_ms;
} cycleiq_alive_counter_t;

typedef struct {
  uint16_t boot_id;
  cycleiq_alive_counter_t heartbeat;
  cycleiq_alive_counter_t walk;
  bool boot_id_differs;
  uint32_t boot_id_differs_ms;
} cycleiq_alive_t;

/* At every BOOT, with the new boot id: no heartbeat and no walk yet. */
void cycleiq_alive_init(cycleiq_alive_t *alive, uint16_t boot_id);

/* Hand in every received frame. Only heartbeats with this library's major and
 * walk frames count. The first of each only gives the value that the next one
 * has to differ from. */
void cycleiq_alive_receive(cycleiq_alive_t *alive, const cycleiq_frame_t *frame,
                           uint32_t now_ms);

/* True from 300 ms after the last alive heartbeat, and before the first. */
bool cycleiq_alive_stale(cycleiq_alive_t *alive, uint32_t now_ms);

/* Whether the rider is asking for walk: until 300 ms after the last walk frame
 * with a changed counter. */
bool cycleiq_alive_walk_requested(cycleiq_alive_t *alive, uint32_t now_ms);

/* True if the ESC has to send info again (all pages) because alive heartbeats
 * have carried another boot id for 1 s. True once, and again every second until
 * the boot id matches. */
bool cycleiq_alive_take_info_due(cycleiq_alive_t *alive, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif
