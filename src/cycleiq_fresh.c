#include "cycleiq_link.h"

#include <stddef.h>
#include <string.h>

/* By path: gen/ is not on the consumers' include path. */
#include "../gen/cycleiq_dbc.h"

#define ESC_LOST_MS 1000u
#define HEARTBEAT_STALE_MS 300u
#define WALK_STALE_MS 300u
#define INFO_RESEND_MS 1000u

#define STALE_PERIODS 3u
#define NEVER_STALE 0u

/* Unsigned, so it stays right when now_ms wraps around. */
static bool elapsed(uint32_t since_ms, uint32_t now_ms, uint32_t duration_ms) {
  return now_ms - since_ms >= duration_ms;
}

/* Display */

typedef struct {
  cycleiq_msg_t msg;
  uint8_t page; /* 0 for a message without pages */
  uint32_t stale_ms;
} fresh_slot_t;

#define STATE_STALE_MS (STALE_PERIODS * CYCLEIQ_DBC_STATE_CYCLE_TIME_MS)
#define LIVE_STALE_MS (STALE_PERIODS * CYCLEIQ_DBC_LIVE_CYCLE_TIME_MS)
#define RIDER_STALE_MS (STALE_PERIODS * CYCLEIQ_DBC_RIDER_CYCLE_TIME_MS)
#define BATTERY_STALE_MS (STALE_PERIODS * CYCLEIQ_DBC_BATTERY_CYCLE_TIME_MS)
#define THERMALS_STALE_MS (STALE_PERIODS * CYCLEIQ_DBC_THERMALS_CYCLE_TIME_MS)
#define COUNTERS_STALE_MS (STALE_PERIODS * CYCLEIQ_DBC_COUNTERS_CYCLE_TIME_MS)

static const fresh_slot_t fresh_slots[CYCLEIQ_FRESH_SLOTS] = {
    {CYCLEIQ_MSG_STATE, 0u, STATE_STALE_MS},
    {CYCLEIQ_MSG_LIVE, 0u, LIVE_STALE_MS},
    {CYCLEIQ_MSG_RIDER, 0u, RIDER_STALE_MS},
    {CYCLEIQ_MSG_BATTERY, 0u, BATTERY_STALE_MS},
    {CYCLEIQ_MSG_THERMALS, 0u, THERMALS_STALE_MS},
    {CYCLEIQ_MSG_COUNTERS, CYCLEIQ_COUNTER_DISTANCE, COUNTERS_STALE_MS},
    {CYCLEIQ_MSG_COUNTERS, CYCLEIQ_COUNTER_ENERGY_DRAWN, COUNTERS_STALE_MS},
    {CYCLEIQ_MSG_COUNTERS, CYCLEIQ_COUNTER_ENERGY_REGEN, COUNTERS_STALE_MS},
    {CYCLEIQ_MSG_COUNTERS, CYCLEIQ_COUNTER_CHARGE_DRAWN, COUNTERS_STALE_MS},
    {CYCLEIQ_MSG_COUNTERS, CYCLEIQ_COUNTER_CHARGE_REGEN, COUNTERS_STALE_MS},
    {CYCLEIQ_MSG_INFO, CYCLEIQ_INFO_PAGE_PROTOCOL, NEVER_STALE},
    {CYCLEIQ_MSG_INFO, CYCLEIQ_INFO_PAGE_APP, NEVER_STALE},
    {CYCLEIQ_MSG_INFO, CYCLEIQ_INFO_PAGE_PARAMS, NEVER_STALE},
};

typedef struct {
  cycleiq_msg_t msg;
  uint8_t page;     /* 0 for a message without pages */
  uint16_t boot_id; /* 0 if the frame doesn't carry one */
} esc_frame_t;

/* False unless it is a valid frame from the ESC. */
static bool read_esc_frame(const cycleiq_frame_t *frame, esc_frame_t *esc) {
  union {
    cycleiq_state_t state;
    cycleiq_live_t live;
    cycleiq_rider_t rider;
    cycleiq_battery_t battery;
    cycleiq_thermals_t thermals;
    cycleiq_counters_t counters;
    cycleiq_info_t info;
    cycleiq_config_response_t config_response;
    cycleiq_tuning_log_t tuning_log;
  } read;

  if (frame == NULL) {
    return false;
  }
  esc->msg = cycleiq_msg_of(frame->id);
  esc->page = 0u;
  esc->boot_id = 0u;

  switch (esc->msg) {
  case CYCLEIQ_MSG_STATE:
    return cycleiq_read_state(frame, &read.state);
  case CYCLEIQ_MSG_LIVE:
    return cycleiq_read_live(frame, &read.live);
  case CYCLEIQ_MSG_RIDER:
    return cycleiq_read_rider(frame, &read.rider);
  case CYCLEIQ_MSG_BATTERY:
    return cycleiq_read_battery(frame, &read.battery);
  case CYCLEIQ_MSG_THERMALS:
    return cycleiq_read_thermals(frame, &read.thermals);
  case CYCLEIQ_MSG_COUNTERS:
    if (!cycleiq_read_counters(frame, &read.counters)) {
      return false;
    }
    esc->page = read.counters.counter;
    esc->boot_id = read.counters.boot_id;
    return true;
  case CYCLEIQ_MSG_INFO:
    if (!cycleiq_read_info(frame, &read.info)) {
      return false;
    }
    esc->page = read.info.page;
    if (read.info.page == CYCLEIQ_INFO_PAGE_PROTOCOL) {
      esc->boot_id = read.info.boot_id;
    }
    return true;
  case CYCLEIQ_MSG_CONFIG_RESPONSE:
    return cycleiq_read_config_response(frame, &read.config_response);
  case CYCLEIQ_MSG_TUNING_LOG:
    return cycleiq_read_tuning_log(frame, &read.tuning_log);
  default:
    return false;
  }
}

static void fresh_forget_all(cycleiq_fresh_t *fresh) {
  memset(fresh->received, 0, sizeof(fresh->received));
}

/* Records what has expired instead of only working it out from the times, or it
 * would be fresh again once now_ms has gone all the way round. */
static void fresh_expire(cycleiq_fresh_t *fresh, uint32_t now_ms) {
  if (elapsed(fresh->esc_frame_ms, now_ms, ESC_LOST_MS)) {
    fresh->esc_lost = true;
    fresh_forget_all(fresh);
  }
  for (size_t i = 0u; i < CYCLEIQ_FRESH_SLOTS; i++) {
    const uint32_t stale_ms = fresh_slots[i].stale_ms;
    if (stale_ms != NEVER_STALE &&
        elapsed(fresh->received_ms[i], now_ms, stale_ms)) {
      fresh->received[i] = false;
    }
  }
}

void cycleiq_fresh_init(cycleiq_fresh_t *fresh, uint32_t now_ms) {
  memset(fresh, 0, sizeof(*fresh));
  fresh->esc_frame_ms = now_ms;
}

bool cycleiq_fresh_receive(cycleiq_fresh_t *fresh, const cycleiq_frame_t *frame,
                           uint32_t now_ms) {
  esc_frame_t esc;
  if (!read_esc_frame(frame, &esc)) {
    return false;
  }

  /* First, so that a silence that this frame ends still counts. */
  fresh_expire(fresh, now_ms);
  fresh->esc_lost = false;
  fresh->esc_frame_ms = now_ms;

  const bool new_boot_id = esc.boot_id != 0u && esc.boot_id != fresh->boot_id;
  if (new_boot_id) {
    fresh->boot_id = esc.boot_id;
    fresh_forget_all(fresh);
  }

  for (size_t i = 0u; i < CYCLEIQ_FRESH_SLOTS; i++) {
    if (fresh_slots[i].msg == esc.msg && fresh_slots[i].page == esc.page) {
      fresh->received[i] = true;
      fresh->received_ms[i] = now_ms;
    }
  }
  return new_boot_id;
}

bool cycleiq_fresh_ok(cycleiq_fresh_t *fresh, cycleiq_msg_t msg,
                      uint32_t now_ms) {
  fresh_expire(fresh, now_ms);
  bool tracked = false;
  for (size_t i = 0u; i < CYCLEIQ_FRESH_SLOTS; i++) {
    if (fresh_slots[i].msg == msg) {
      if (!fresh->received[i]) {
        return false;
      }
      tracked = true;
    }
  }
  return tracked;
}

bool cycleiq_fresh_page_ok(cycleiq_fresh_t *fresh, cycleiq_msg_t msg,
                           uint8_t page, uint32_t now_ms) {
  fresh_expire(fresh, now_ms);
  for (size_t i = 0u; i < CYCLEIQ_FRESH_SLOTS; i++) {
    if (fresh_slots[i].msg == msg && fresh_slots[i].page == page) {
      return fresh->received[i];
    }
  }
  return false;
}

bool cycleiq_esc_lost(cycleiq_fresh_t *fresh, uint32_t now_ms) {
  fresh_expire(fresh, now_ms);
  return fresh->esc_lost;
}

uint16_t cycleiq_fresh_boot_id(const cycleiq_fresh_t *fresh) {
  return fresh->boot_id;
}

/* ESC */

/* True if the value shows that the sender is alive. */
static bool alive_counter_receive(cycleiq_alive_counter_t *counter,
                                  uint8_t value, uint32_t now_ms) {
  const bool changed = counter->seen && value != counter->last;
  counter->seen = true;
  counter->last = value;
  if (changed) {
    counter->alive = true;
    counter->alive_ms = now_ms;
  }
  return changed;
}

/* Keeps the last value: repeating it later is still no sign of life. */
static void alive_counter_expire(cycleiq_alive_counter_t *counter,
                                 uint32_t now_ms, uint32_t stale_ms) {
  if (elapsed(counter->alive_ms, now_ms, stale_ms)) {
    counter->alive = false;
  }
}

/* Records what has expired, for the same reason as fresh_expire(). */
static void alive_expire(cycleiq_alive_t *alive, uint32_t now_ms) {
  alive_counter_expire(&alive->heartbeat, now_ms, HEARTBEAT_STALE_MS);
  alive_counter_expire(&alive->walk, now_ms, WALK_STALE_MS);
  if (!alive->heartbeat.alive) {
    alive->boot_id_differs = false;
  }
}

static void alive_check_boot_id(cycleiq_alive_t *alive, uint16_t esc_boot_id,
                                uint32_t now_ms) {
  const bool differs = esc_boot_id != alive->boot_id;
  if (differs && !alive->boot_id_differs) {
    alive->boot_id_differs_ms = now_ms;
  }
  alive->boot_id_differs = differs;
}

void cycleiq_alive_init(cycleiq_alive_t *alive, uint16_t boot_id) {
  memset(alive, 0, sizeof(*alive));
  alive->boot_id = boot_id;
}

void cycleiq_alive_receive(cycleiq_alive_t *alive, const cycleiq_frame_t *frame,
                           uint32_t now_ms) {
  cycleiq_heartbeat_t heartbeat;
  cycleiq_walk_t walk;

  /* First, so that a gap that this frame ends still counts. */
  alive_expire(alive, now_ms);
  if (cycleiq_read_heartbeat(frame, &heartbeat)) {
    if (heartbeat.proto_major == CYCLEIQ_PROTOCOL_MAJOR &&
        alive_counter_receive(&alive->heartbeat, heartbeat.seq, now_ms)) {
      alive_check_boot_id(alive, heartbeat.esc_boot_id, now_ms);
    }
  } else if (cycleiq_read_walk(frame, &walk)) {
    alive_counter_receive(&alive->walk, walk.counter, now_ms);
  }
}

bool cycleiq_alive_stale(cycleiq_alive_t *alive, uint32_t now_ms) {
  alive_expire(alive, now_ms);
  return !alive->heartbeat.alive;
}

bool cycleiq_alive_walk_requested(cycleiq_alive_t *alive, uint32_t now_ms) {
  alive_expire(alive, now_ms);
  return alive->walk.alive;
}

bool cycleiq_alive_take_info_due(cycleiq_alive_t *alive, uint32_t now_ms) {
  alive_expire(alive, now_ms);
  if (!alive->boot_id_differs ||
      !elapsed(alive->boot_id_differs_ms, now_ms, INFO_RESEND_MS)) {
    return false;
  }
  alive->boot_id_differs_ms = now_ms;
  return true;
}
