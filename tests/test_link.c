#include "cycleiq_link.h"

#include <assert.h>
#include <stddef.h>
#include <string.h>

/* Every timeline starts here and is run from both, so that each one also
 * crosses the wrap-around of now_ms. */
static const uint32_t starts_ms[] = {0u, UINT32_MAX - 400u};
#define STARTS (sizeof(starts_ms) / sizeof(starts_ms[0]))

#define BOOT_ID 1000u

/* The ESC's frames */

static cycleiq_frame_t state_frame(void) {
  const cycleiq_state_t state = {.power_state = CYCLEIQ_POWER_STATE_READY};
  cycleiq_frame_t frame;
  assert(cycleiq_build_state(&frame, &state));
  return frame;
}

static cycleiq_frame_t live_frame(void) {
  const cycleiq_live_t live = {.speed_ckph_valid = true, .speed_ckph = 2530u};
  cycleiq_frame_t frame;
  assert(cycleiq_build_live(&frame, &live));
  return frame;
}

static cycleiq_frame_t rider_frame(void) {
  const cycleiq_rider_t rider = {0};
  cycleiq_frame_t frame;
  assert(cycleiq_build_rider(&frame, &rider));
  return frame;
}

static cycleiq_frame_t battery_frame(void) {
  const cycleiq_battery_t battery = {0};
  cycleiq_frame_t frame;
  assert(cycleiq_build_battery(&frame, &battery));
  return frame;
}

static cycleiq_frame_t thermals_frame(void) {
  const cycleiq_thermals_t thermals = {0};
  cycleiq_frame_t frame;
  assert(cycleiq_build_thermals(&frame, &thermals));
  return frame;
}

static cycleiq_frame_t counters_frame(uint8_t counter, uint16_t boot_id) {
  const cycleiq_counters_t counters = {.counter = counter, .boot_id = boot_id};
  cycleiq_frame_t frame;
  assert(cycleiq_build_counters(&frame, &counters));
  return frame;
}

static cycleiq_frame_t info_frame(uint8_t page, uint16_t boot_id) {
  const cycleiq_info_t info = {
      .page = page, .proto_major = 1u, .boot_id = boot_id, .gear_count = 5u};
  cycleiq_frame_t frame;
  assert(cycleiq_build_info(&frame, &info));
  return frame;
}

static cycleiq_frame_t config_response_frame(void) {
  const cycleiq_config_response_t response = {
      .op = CYCLEIQ_CONFIG_RESPONSE_OP_READ, .txn = 1u};
  cycleiq_frame_t frame;
  assert(cycleiq_build_config_response(&frame, &response));
  return frame;
}

static cycleiq_frame_t tuning_log_frame(void) {
  const cycleiq_tuning_log_t log = {.page = CYCLEIQ_TUNING_LOG_PAGE_INPUTS};
  cycleiq_frame_t frame;
  assert(cycleiq_build_tuning_log(&frame, &log));
  return frame;
}

/* The display's frames */

static cycleiq_frame_t heartbeat_frame(uint8_t major, uint8_t seq,
                                       uint16_t esc_boot_id) {
  const cycleiq_heartbeat_t heartbeat = {
      .proto_major = major, .seq = seq, .esc_boot_id = esc_boot_id};
  cycleiq_frame_t frame;
  assert(cycleiq_build_heartbeat(&frame, &heartbeat));
  return frame;
}

static cycleiq_frame_t walk_frame(uint8_t counter) {
  const cycleiq_walk_t walk = {.counter = counter};
  cycleiq_frame_t frame;
  assert(cycleiq_build_walk(&frame, &walk));
  return frame;
}

/* cycleiq_fresh_t */

static bool fresh_receive(cycleiq_fresh_t *fresh, cycleiq_frame_t frame,
                          uint32_t now_ms) {
  return cycleiq_fresh_receive(fresh, &frame, now_ms);
}

/* Received once at t0 while other frames keep the ESC from being lost: fresh
 * until just before stale_ms, stale from then on. */
static void assert_stale_after(uint32_t t0, cycleiq_frame_t frame,
                               cycleiq_msg_t msg, uint32_t stale_ms) {
  cycleiq_fresh_t fresh;
  cycleiq_fresh_init(&fresh, t0);
  assert(!cycleiq_fresh_ok(&fresh, msg, t0));

  fresh_receive(&fresh, frame, t0);
  for (uint32_t ms = 0u; ms < stale_ms + 1000u; ms++) {
    if (ms % 100u == 0u) {
      fresh_receive(&fresh, config_response_frame(), t0 + ms);
    }
    assert(cycleiq_fresh_ok(&fresh, msg, t0 + ms) == (ms < stale_ms));
    assert(cycleiq_fresh_page_ok(&fresh, msg, 0u, t0 + ms) == (ms < stale_ms));
  }

  fresh_receive(&fresh, frame, t0 + stale_ms + 1000u);
  assert(cycleiq_fresh_ok(&fresh, msg, t0 + stale_ms + 1000u));
}

static void test_telemetry_goes_stale(uint32_t t0) {
  assert_stale_after(t0, state_frame(), CYCLEIQ_MSG_STATE, 1500u);
  assert_stale_after(t0, live_frame(), CYCLEIQ_MSG_LIVE, 150u);
  assert_stale_after(t0, rider_frame(), CYCLEIQ_MSG_RIDER, 300u);
  assert_stale_after(t0, battery_frame(), CYCLEIQ_MSG_BATTERY, 3000u);
  assert_stale_after(t0, thermals_frame(), CYCLEIQ_MSG_THERMALS, 3000u);
}

static void test_counters_go_stale_per_page(uint32_t t0) {
  cycleiq_fresh_t fresh;
  cycleiq_fresh_init(&fresh, t0);

  /* One page every 100 ms, so page n goes stale at n * 100 + 3000. */
  for (uint8_t page = 0u; page < 5u; page++) {
    assert(!cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_COUNTERS, t0 + page * 100u));
    fresh_receive(&fresh, counters_frame(page, BOOT_ID), t0 + page * 100u);
  }
  for (uint32_t ms = 400u; ms < 4000u; ms += 50u) {
    fresh_receive(&fresh, live_frame(), t0 + ms);
    for (uint8_t page = 0u; page < 5u; page++) {
      assert(cycleiq_fresh_page_ok(&fresh, CYCLEIQ_MSG_COUNTERS, page,
                                   t0 + ms) == (ms < page * 100u + 3000u));
    }
    /* Only as fresh as the oldest page. */
    assert(cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_COUNTERS, t0 + ms) ==
           (ms < 3000u));
  }
}

static void test_info_never_goes_stale(uint32_t t0) {
  cycleiq_fresh_t fresh;
  cycleiq_fresh_init(&fresh, t0);

  fresh_receive(&fresh, info_frame(CYCLEIQ_INFO_PAGE_PROTOCOL, BOOT_ID), t0);
  fresh_receive(&fresh, info_frame(CYCLEIQ_INFO_PAGE_APP, 0u), t0);
  assert(cycleiq_fresh_page_ok(&fresh, CYCLEIQ_MSG_INFO,
                               CYCLEIQ_INFO_PAGE_PROTOCOL, t0));
  assert(!cycleiq_fresh_page_ok(&fresh, CYCLEIQ_MSG_INFO,
                                CYCLEIQ_INFO_PAGE_PARAMS, t0));
  assert(!cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_INFO, t0));
  fresh_receive(&fresh, info_frame(CYCLEIQ_INFO_PAGE_PARAMS, 0u), t0);

  for (uint32_t ms = 0u; ms < 100000u; ms += 500u) {
    fresh_receive(&fresh, state_frame(), t0 + ms);
    assert(cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_INFO, t0 + ms));
  }
}

static void test_untracked_messages_are_not_fresh(uint32_t t0) {
  cycleiq_fresh_t fresh;
  cycleiq_fresh_init(&fresh, t0);
  fresh_receive(&fresh, config_response_frame(), t0);
  fresh_receive(&fresh, tuning_log_frame(), t0);
  fresh_receive(&fresh, live_frame(), t0);

  assert(!cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_CONFIG_RESPONSE, t0));
  assert(!cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_TUNING_LOG, t0));
  assert(!cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_UNKNOWN, t0));
  assert(!cycleiq_fresh_page_ok(&fresh, CYCLEIQ_MSG_LIVE, 1u, t0));
}

static void test_esc_lost_after_1_s(uint32_t t0) {
  const cycleiq_frame_t frames[] = {
      state_frame(),
      live_frame(),
      rider_frame(),
      battery_frame(),
      thermals_frame(),
      counters_frame(CYCLEIQ_COUNTER_DISTANCE, BOOT_ID),
      tuning_log_frame(),
      config_response_frame(),
      info_frame(CYCLEIQ_INFO_PAGE_PROTOCOL, BOOT_ID),
  };
  cycleiq_fresh_t fresh;
  cycleiq_fresh_init(&fresh, t0);
  assert(!cycleiq_esc_lost(&fresh, t0 + 999u));
  assert(cycleiq_esc_lost(&fresh, t0 + 1000u));

  /* Any of the ESC's frames ends it, and the silence is counted from there. */
  uint32_t now_ms = t0 + 1000u;
  for (size_t i = 0u; i < sizeof(frames) / sizeof(frames[0]); i++) {
    fresh_receive(&fresh, frames[i], now_ms);
    assert(!cycleiq_esc_lost(&fresh, now_ms));
    assert(!cycleiq_esc_lost(&fresh, now_ms + 999u));
    now_ms += 1000u;
    assert(cycleiq_esc_lost(&fresh, now_ms));
  }
}

static void test_losing_the_esc_blanks_everything(uint32_t t0) {
  /* Whether or not anyone asked during the silence. */
  for (int asked = 0; asked < 2; asked++) {
    cycleiq_fresh_t fresh;
    cycleiq_fresh_init(&fresh, t0);
    assert(fresh_receive(&fresh,
                         info_frame(CYCLEIQ_INFO_PAGE_PROTOCOL, BOOT_ID), t0));
    fresh_receive(&fresh, battery_frame(), t0);
    if (asked) {
      assert(cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_BATTERY, t0 + 999u));
      assert(!cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_BATTERY, t0 + 1000u));
    }

    /* The same boot id is back, which is no news, but info is needed again. */
    const cycleiq_frame_t back =
        counters_frame(CYCLEIQ_COUNTER_DISTANCE, BOOT_ID);
    assert(!fresh_receive(&fresh, back, t0 + 1000u));
    assert(!cycleiq_esc_lost(&fresh, t0 + 1000u));
    assert(!cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_BATTERY, t0 + 1000u));
    assert(!cycleiq_fresh_page_ok(&fresh, CYCLEIQ_MSG_INFO,
                                  CYCLEIQ_INFO_PAGE_PROTOCOL, t0 + 1000u));
    assert(cycleiq_fresh_boot_id(&fresh) == BOOT_ID);
  }
}

static void test_new_boot_id(uint32_t t0) {
  cycleiq_fresh_t fresh;
  cycleiq_fresh_init(&fresh, t0);
  assert(cycleiq_fresh_boot_id(&fresh) == 0u);
  assert(!fresh_receive(&fresh, state_frame(), t0));

  /* The first one, then a repeat, then pages that don't carry it. */
  assert(fresh_receive(&fresh, info_frame(CYCLEIQ_INFO_PAGE_PROTOCOL, BOOT_ID),
                       t0));
  assert(cycleiq_fresh_boot_id(&fresh) == BOOT_ID);
  assert(!fresh_receive(&fresh,
                        counters_frame(CYCLEIQ_COUNTER_DISTANCE, BOOT_ID), t0));
  assert(!fresh_receive(&fresh, info_frame(CYCLEIQ_INFO_PAGE_APP, 0u), t0));
  assert(!fresh_receive(&fresh, info_frame(CYCLEIQ_INFO_PAGE_PARAMS, 0u), t0));
  fresh_receive(&fresh, state_frame(), t0);
  assert(cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_INFO, t0));

  /* The ESC restarted: only the frame that says so is fresh. */
  assert(fresh_receive(
      &fresh, counters_frame(CYCLEIQ_COUNTER_CHARGE_REGEN, BOOT_ID + 1u), t0));
  assert(cycleiq_fresh_boot_id(&fresh) == BOOT_ID + 1u);
  assert(cycleiq_fresh_page_ok(&fresh, CYCLEIQ_MSG_COUNTERS,
                               CYCLEIQ_COUNTER_CHARGE_REGEN, t0));
  assert(!cycleiq_fresh_page_ok(&fresh, CYCLEIQ_MSG_COUNTERS,
                                CYCLEIQ_COUNTER_DISTANCE, t0));
  assert(!cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_STATE, t0));
  assert(!cycleiq_fresh_page_ok(&fresh, CYCLEIQ_MSG_INFO,
                                CYCLEIQ_INFO_PAGE_PROTOCOL, t0));
}

static void test_other_frames_are_no_sign_of_the_esc(uint32_t t0) {
  cycleiq_frame_t bad_speed = live_frame();
  bad_speed.data[0] = 0x99u; /* 15001 */
  bad_speed.data[1] = 0x3Au;
  cycleiq_frame_t short_state = state_frame();
  short_state.len = 7u;
  cycleiq_frame_t vesc_packet = state_frame();
  vesc_packet.id = 0x00000901u;

  cycleiq_fresh_t fresh;
  cycleiq_fresh_init(&fresh, t0);
  fresh_receive(&fresh, live_frame(), t0);
  assert(!fresh_receive(&fresh, bad_speed, t0 + 100u));
  assert(!fresh_receive(&fresh, short_state, t0 + 100u));
  assert(!fresh_receive(&fresh, vesc_packet, t0 + 100u));
  assert(!fresh_receive(&fresh, heartbeat_frame(1u, 0u, 7u), t0 + 100u));
  assert(!cycleiq_fresh_receive(&fresh, NULL, t0 + 100u));

  assert(!cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_STATE, t0 + 100u));
  assert(!cycleiq_fresh_ok(&fresh, CYCLEIQ_MSG_LIVE, t0 + 150u));
  assert(cycleiq_esc_lost(&fresh, t0 + 1000u));
}

/* Asked every minute, nothing comes back when now_ms has gone all the way
 * round to the time of the last frame. */
static void test_stale_stays_stale_after_a_full_wrap(void) {
  cycleiq_fresh_t lost;
  cycleiq_fresh_t live_stopped;
  cycleiq_alive_t alive;
  cycleiq_fresh_init(&lost, 0u);
  cycleiq_fresh_init(&live_stopped, 0u);
  cycleiq_alive_init(&alive, BOOT_ID);
  fresh_receive(&live_stopped, live_frame(), 0u);
  for (uint8_t i = 0u; i < 2u; i++) {
    const cycleiq_frame_t heartbeat = heartbeat_frame(1u, i, 0u);
    const cycleiq_frame_t walk = walk_frame(i);
    cycleiq_alive_receive(&alive, &heartbeat, 0u);
    cycleiq_alive_receive(&alive, &walk, 0u);
  }

  for (uint32_t ms = 60000u; ms < UINT32_MAX - 60000u; ms += 60000u) {
    assert(cycleiq_esc_lost(&lost, ms));
    fresh_receive(&live_stopped, state_frame(), ms);
    assert(cycleiq_alive_stale(&alive, ms));
  }
  assert(cycleiq_esc_lost(&lost, 0u));
  fresh_receive(&live_stopped, state_frame(), UINT32_MAX);
  assert(!cycleiq_esc_lost(&live_stopped, 0u));
  assert(!cycleiq_fresh_ok(&live_stopped, CYCLEIQ_MSG_LIVE, 0u));
  assert(cycleiq_alive_stale(&alive, 0u));
  assert(!cycleiq_alive_walk_requested(&alive, 0u));
}

/* cycleiq_alive_t */

static void alive_receive(cycleiq_alive_t *alive, cycleiq_frame_t frame,
                          uint32_t now_ms) {
  cycleiq_alive_receive(alive, &frame, now_ms);
}

static void test_heartbeat_goes_stale_after_300_ms(uint32_t t0) {
  cycleiq_alive_t alive;
  cycleiq_alive_init(&alive, BOOT_ID);
  assert(cycleiq_alive_stale(&alive, t0));

  /* One value doesn't show a change yet. */
  alive_receive(&alive, heartbeat_frame(1u, 254u, BOOT_ID), t0);
  assert(cycleiq_alive_stale(&alive, t0));

  /* 255 -> 0 is a change like any other. */
  for (uint32_t i = 1u; i <= 10u; i++) {
    const uint8_t seq = (uint8_t)(254u + i);
    alive_receive(&alive, heartbeat_frame(1u, seq, BOOT_ID), t0 + i * 100u);
    assert(!cycleiq_alive_stale(&alive, t0 + i * 100u));
  }
  assert(!cycleiq_alive_stale(&alive, t0 + 1299u));
  assert(cycleiq_alive_stale(&alive, t0 + 1300u));

  alive_receive(&alive, heartbeat_frame(1u, 100u, BOOT_ID), t0 + 2000u);
  assert(!cycleiq_alive_stale(&alive, t0 + 2000u));
}

static void test_repeated_heartbeat_is_not_alive(uint32_t t0) {
  cycleiq_alive_t alive;
  cycleiq_alive_init(&alive, BOOT_ID);
  alive_receive(&alive, heartbeat_frame(1u, 1u, BOOT_ID), t0);
  alive_receive(&alive, heartbeat_frame(1u, 2u, BOOT_ID), t0 + 100u);

  for (uint32_t ms = 101u; ms < 2000u; ms++) {
    alive_receive(&alive, heartbeat_frame(1u, 2u, BOOT_ID), t0 + ms);
    assert(cycleiq_alive_stale(&alive, t0 + ms) == (ms >= 400u));
  }

  /* Nor is one that was stuck from the start. */
  cycleiq_alive_init(&alive, BOOT_ID);
  for (uint32_t ms = 0u; ms < 1000u; ms += 100u) {
    alive_receive(&alive, heartbeat_frame(1u, 0u, BOOT_ID), t0 + ms);
    assert(cycleiq_alive_stale(&alive, t0 + ms));
  }
}

static void test_other_major_is_not_alive(uint32_t t0) {
  const uint8_t majors[] = {0u, 2u, 255u};
  for (size_t i = 0u; i < sizeof(majors); i++) {
    cycleiq_alive_t alive;
    cycleiq_alive_init(&alive, BOOT_ID);
    for (uint8_t seq = 0u; seq < 20u; seq++) {
      const uint32_t now_ms = t0 + seq * 100u;
      alive_receive(&alive, heartbeat_frame(majors[i], seq, 0u), now_ms);
      assert(cycleiq_alive_stale(&alive, now_ms));
      assert(!cycleiq_alive_take_info_due(&alive, now_ms));
    }
  }
}

static void test_newer_minor_is_alive(uint32_t t0) {
  cycleiq_alive_t alive;
  cycleiq_alive_init(&alive, BOOT_ID);
  for (uint8_t seq = 0u; seq < 2u; seq++) {
    const cycleiq_heartbeat_t heartbeat = {
        .proto_major = 1u, .proto_minor = 9u, .seq = seq};
    cycleiq_frame_t frame;
    assert(cycleiq_build_heartbeat(&frame, &heartbeat));
    cycleiq_alive_receive(&alive, &frame, t0);
  }
  assert(!cycleiq_alive_stale(&alive, t0));
}

static void test_other_frames_are_no_heartbeat(uint32_t t0) {
  cycleiq_alive_t alive;
  cycleiq_alive_init(&alive, BOOT_ID);
  alive_receive(&alive, heartbeat_frame(1u, 1u, BOOT_ID), t0);

  cycleiq_frame_t short_heartbeat = heartbeat_frame(1u, 2u, BOOT_ID);
  short_heartbeat.len = 7u;
  alive_receive(&alive, short_heartbeat, t0);
  alive_receive(&alive, state_frame(), t0);
  alive_receive(&alive, walk_frame(1u), t0);
  alive_receive(&alive, walk_frame(2u), t0);
  cycleiq_alive_receive(&alive, NULL, t0);
  assert(cycleiq_alive_stale(&alive, t0));
}

static void test_walk_drops_after_300_ms(uint32_t t0) {
  cycleiq_alive_t alive;
  cycleiq_alive_init(&alive, BOOT_ID);
  assert(!cycleiq_alive_walk_requested(&alive, t0));
  alive_receive(&alive, walk_frame(254u), t0);
  assert(!cycleiq_alive_walk_requested(&alive, t0));

  for (uint32_t i = 1u; i <= 3u; i++) {
    alive_receive(&alive, walk_frame((uint8_t)(254u + i)), t0 + i * 100u);
    assert(cycleiq_alive_walk_requested(&alive, t0 + i * 100u));
  }

  /* Neither the last counter again nor heartbeats extend it. */
  for (uint32_t ms = 301u; ms < 2000u; ms++) {
    alive_receive(&alive, walk_frame(1u), t0 + ms);
    alive_receive(&alive, heartbeat_frame(1u, (uint8_t)ms, BOOT_ID), t0 + ms);
    assert(cycleiq_alive_walk_requested(&alive, t0 + ms) == (ms < 600u));
  }

  /* The next press goes on counting, so its first frame is a change. */
  alive_receive(&alive, walk_frame(2u), t0 + 2000u);
  assert(cycleiq_alive_walk_requested(&alive, t0 + 2000u));
}

static void test_info_is_due_after_1_s_of_another_boot_id(uint32_t t0) {
  cycleiq_alive_t alive;
  cycleiq_alive_init(&alive, BOOT_ID);
  uint8_t seq = 0u;
  alive_receive(&alive, heartbeat_frame(1u, seq++, 0u), t0);

  /* Counted from the first alive heartbeat, then once a second, whatever the
   * other boot id is. */
  for (uint32_t ms = 0u; ms < 3500u; ms++) {
    if (ms % 100u == 0u) {
      const uint16_t other = ms < 500u ? 0u : BOOT_ID - 1u;
      alive_receive(&alive, heartbeat_frame(1u, seq++, other), t0 + ms);
    }
    assert(cycleiq_alive_take_info_due(&alive, t0 + ms) ==
           (ms != 0u && ms % 1000u == 0u));
  }

  /* A matching one ends it, and the next mismatch starts a new second. */
  alive_receive(&alive, heartbeat_frame(1u, seq++, BOOT_ID), t0 + 3500u);
  for (uint32_t ms = 3600u; ms < 4600u; ms += 100u) {
    alive_receive(&alive, heartbeat_frame(1u, seq++, 0u), t0 + ms);
    assert(!cycleiq_alive_take_info_due(&alive, t0 + ms));
  }
  alive_receive(&alive, heartbeat_frame(1u, seq++, 0u), t0 + 4600u);
  assert(cycleiq_alive_take_info_due(&alive, t0 + 4600u));
}

static void test_info_is_not_due_without_a_display(uint32_t t0) {
  cycleiq_alive_t alive;
  cycleiq_alive_init(&alive, BOOT_ID);
  alive_receive(&alive, heartbeat_frame(1u, 0u, 0u), t0);
  alive_receive(&alive, heartbeat_frame(1u, 1u, 0u), t0);

  /* The gap starts a new second, though nobody asked during it. */
  alive_receive(&alive, heartbeat_frame(1u, 2u, 0u), t0 + 999u);
  alive_receive(&alive, heartbeat_frame(1u, 3u, 0u), t0 + 1000u);
  assert(!cycleiq_alive_take_info_due(&alive, t0 + 1000u));
  assert(!cycleiq_alive_take_info_due(&alive, t0 + 1999u));
}

int main(void) {
  for (size_t i = 0u; i < STARTS; i++) {
    const uint32_t t0 = starts_ms[i];
    test_telemetry_goes_stale(t0);
    test_counters_go_stale_per_page(t0);
    test_info_never_goes_stale(t0);
    test_untracked_messages_are_not_fresh(t0);
    test_esc_lost_after_1_s(t0);
    test_losing_the_esc_blanks_everything(t0);
    test_new_boot_id(t0);
    test_other_frames_are_no_sign_of_the_esc(t0);
    test_heartbeat_goes_stale_after_300_ms(t0);
    test_repeated_heartbeat_is_not_alive(t0);
    test_other_major_is_not_alive(t0);
    test_newer_minor_is_alive(t0);
    test_other_frames_are_no_heartbeat(t0);
    test_walk_drops_after_300_ms(t0);
    test_info_is_due_after_1_s_of_another_boot_id(t0);
    test_info_is_not_due_without_a_display(t0);
  }
  test_stale_stays_stale_after_a_full_wrap();
  return 0;
}
