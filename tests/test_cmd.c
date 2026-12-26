#include "cycleiq_link.h"

#include <assert.h>
#include <stddef.h>

/* Every timeline starts here and is run from both, so that each one also
 * crosses the wrap-around of now_ms. */
static const uint32_t starts_ms[] = {0u, UINT32_MAX - 250u};
#define STARTS (sizeof(starts_ms) / sizeof(starts_ms[0]))

#define GEAR_UP CYCLEIQ_COMMAND_GEAR_UP
#define APPLIED CYCLEIQ_COMMAND_RESULT_APPLIED
#define AT_LIMIT CYCLEIQ_COMMAND_RESULT_AT_LIMIT

/* Display */

static cycleiq_frame_t state_frame(uint8_t cmd_seq, uint8_t cmd_result) {
  const cycleiq_state_t state = {.power_state = CYCLEIQ_POWER_STATE_READY,
                                 .cmd_seq = cmd_seq,
                                 .cmd_result = cmd_result};
  cycleiq_frame_t frame;
  assert(cycleiq_build_state(&frame, &state));
  return frame;
}

static void assert_nothing(cycleiq_cmd_tx_t *tx, uint32_t now_ms) {
  cycleiq_frame_t frame;
  cycleiq_command_t timed_out;
  assert(cycleiq_cmd_tx_poll(tx, now_ms, &frame, &timed_out) ==
         CYCLEIQ_CMD_TX_NOTHING);
}

static cycleiq_command_t assert_sends(cycleiq_cmd_tx_t *tx, uint32_t now_ms) {
  cycleiq_frame_t frame;
  cycleiq_command_t timed_out;
  cycleiq_command_t sent;
  assert(cycleiq_cmd_tx_poll(tx, now_ms, &frame, &timed_out) ==
         CYCLEIQ_CMD_TX_SEND);
  assert(cycleiq_read_command(&frame, &sent));
  return sent;
}

static cycleiq_command_t assert_times_out(cycleiq_cmd_tx_t *tx,
                                          uint32_t now_ms) {
  cycleiq_frame_t frame;
  cycleiq_command_t timed_out;
  assert(cycleiq_cmd_tx_poll(tx, now_ms, &frame, &timed_out) ==
         CYCLEIQ_CMD_TX_TIMED_OUT);
  return timed_out;
}

/* Whether a state frame with this number answers the command in flight. */
static bool answers(cycleiq_cmd_tx_t *tx, uint8_t cmd_seq) {
  const cycleiq_frame_t frame = state_frame(cmd_seq, APPLIED);
  cycleiq_command_t answered;
  uint8_t result;
  if (!cycleiq_cmd_tx_receive(tx, &frame, &answered, &result)) {
    return false;
  }
  assert(answered.seq == cmd_seq && result == APPLIED);
  return true;
}

static void test_burst_goes_out_in_order_one_at_a_time(uint32_t t0) {
  cycleiq_cmd_tx_t tx;
  cycleiq_cmd_tx_init(&tx);
  assert_nothing(&tx, t0);

  /* Before the first poll; the args tell them apart. */
  for (uint8_t i = 1u; i <= 5u; i++) {
    assert(cycleiq_cmd_tx_submit(&tx, CYCLEIQ_COMMAND_SET_MODE, 10u + i));
  }
  assert(!cycleiq_cmd_tx_submit(&tx, GEAR_UP, 0u));

  for (uint8_t i = 1u; i <= 5u; i++) {
    const uint32_t now_ms = t0 + i * 50u;
    const cycleiq_command_t sent = assert_sends(&tx, now_ms);
    assert(sent.seq == i && sent.arg == 10u + i);
    assert(sent.cmd == CYCLEIQ_COMMAND_SET_MODE);
    assert_nothing(&tx, now_ms);
    assert_nothing(&tx, now_ms + 49u);

    const cycleiq_frame_t state = state_frame(i, AT_LIMIT);
    cycleiq_command_t answered;
    uint8_t result;
    assert(cycleiq_cmd_tx_receive(&tx, &state, &answered, &result));
    assert(answered.seq == i && answered.arg == 10u + i);
    assert(answered.cmd == CYCLEIQ_COMMAND_SET_MODE);
    assert(result == AT_LIMIT);
  }
  assert_nothing(&tx, t0 + 1000u);
}

static void test_full_queue_refuses_until_an_answer(uint32_t t0) {
  cycleiq_cmd_tx_t tx;
  cycleiq_cmd_tx_init(&tx);
  assert(cycleiq_cmd_tx_submit(&tx, GEAR_UP, 0u));
  assert_sends(&tx, t0);
  for (int i = 0; i < 4; i++) {
    assert(cycleiq_cmd_tx_submit(&tx, GEAR_UP, 0u));
  }
  assert(!cycleiq_cmd_tx_submit(&tx, GEAR_UP, 0u));
  assert(answers(&tx, 1u));
  assert(cycleiq_cmd_tx_submit(&tx, GEAR_UP, 0u));
  assert(!cycleiq_cmd_tx_submit(&tx, GEAR_UP, 0u));
}

static void test_gives_up_after_5_resends(uint32_t t0) {
  cycleiq_cmd_tx_t tx;
  cycleiq_cmd_tx_init(&tx);
  assert(cycleiq_cmd_tx_submit(&tx, GEAR_UP, 0u));
  assert(cycleiq_cmd_tx_submit(&tx, CYCLEIQ_COMMAND_GEAR_DOWN, 0u));

  for (uint32_t ms = 0u; ms < 600u; ms++) {
    if (ms % 100u == 0u) {
      const cycleiq_command_t sent = assert_sends(&tx, t0 + ms);
      assert(sent.seq == 1u && sent.cmd == GEAR_UP);
    } else {
      assert_nothing(&tx, t0 + ms);
    }
  }
  const cycleiq_command_t timed_out = assert_times_out(&tx, t0 + 600u);
  assert(timed_out.seq == 1u && timed_out.cmd == GEAR_UP);

  /* The next one has all its sends, and a late answer isn't taken for its. */
  assert(!answers(&tx, 1u));
  for (uint32_t ms = 600u; ms < 1200u; ms += 100u) {
    assert(assert_sends(&tx, t0 + ms).seq == 2u);
    assert(!answers(&tx, 1u));
  }
  assert(answers(&tx, 2u)); /* just in time */
  assert_nothing(&tx, t0 + 1200u);
}

static void test_only_its_own_number_answers(uint32_t t0) {
  cycleiq_cmd_tx_t tx;
  cycleiq_cmd_tx_init(&tx);
  assert(!answers(&tx, 0u));
  assert(cycleiq_cmd_tx_submit(&tx, GEAR_UP, 0u));
  assert(!answers(&tx, 0u)); /* waiting, so it has no number yet */
  assert(assert_sends(&tx, t0).seq == 1u);
  assert(!answers(&tx, 0u));
  assert(!answers(&tx, 2u));

  cycleiq_frame_t malformed = state_frame(1u, APPLIED);
  malformed.len = 7u;
  cycleiq_command_t answered;
  uint8_t result;
  assert(!cycleiq_cmd_tx_receive(&tx, &malformed, &answered, &result));
  assert(!cycleiq_cmd_tx_receive(&tx, NULL, &answered, &result));

  assert(answers(&tx, 1u));
  assert(!answers(&tx, 1u));
}

static void test_numbers_wrap_from_255_to_1(uint32_t t0) {
  cycleiq_cmd_tx_t tx;
  cycleiq_cmd_tx_init(&tx);
  for (uint32_t i = 0u; i < 600u; i++) {
    const uint8_t seq = (uint8_t)(i % 255u + 1u);
    assert(cycleiq_cmd_tx_submit(&tx, GEAR_UP, 0u));
    assert(assert_sends(&tx, t0 + i).seq == seq);
    assert(answers(&tx, seq));
  }
}

static void test_reset_sends_nothing_until_the_next_press(uint32_t t0) {
  cycleiq_cmd_tx_t tx;
  cycleiq_cmd_tx_init(&tx);
  for (int i = 0; i < 3; i++) {
    assert(cycleiq_cmd_tx_submit(&tx, GEAR_UP, 0u));
  }
  assert_sends(&tx, t0);
  cycleiq_cmd_tx_reset(&tx);
  for (uint32_t ms = 0u; ms < 1000u; ms++) {
    assert_nothing(&tx, t0 + ms);
  }

  /* Numbered on, or an ESC that got the first one would ignore this one. */
  assert(cycleiq_cmd_tx_submit(&tx, CYCLEIQ_COMMAND_GEAR_DOWN, 0u));
  const cycleiq_command_t sent = assert_sends(&tx, t0 + 1000u);
  assert(sent.seq == 2u && sent.cmd == CYCLEIQ_COMMAND_GEAR_DOWN);
  assert(!answers(&tx, 1u));
  assert(answers(&tx, 2u));
}

/* A display that restarted counts from 1 again, but the ESC may not have. */
static void test_skips_the_number_the_esc_has(uint32_t t0) {
  cycleiq_cmd_tx_t tx;
  cycleiq_cmd_tx_init(&tx);
  assert(!answers(&tx, 1u));
  assert(cycleiq_cmd_tx_submit(&tx, GEAR_UP, 0u));
  assert(!answers(&tx, 1u));
  assert(assert_sends(&tx, t0).seq == 2u);
}

/* ESC */

static cycleiq_frame_t command_frame(uint8_t seq, uint8_t cmd, uint8_t arg) {
  const cycleiq_command_t command = {.seq = seq, .cmd = cmd, .arg = arg};
  cycleiq_frame_t frame;
  assert(cycleiq_build_command(&frame, &command));
  return frame;
}

static cycleiq_cmd_rx_event_t accept_seq(cycleiq_cmd_rx_t *rx, uint8_t seq) {
  const cycleiq_frame_t frame = command_frame(seq, GEAR_UP, 0u);
  cycleiq_command_t command;
  return cycleiq_cmd_rx_accept(rx, &frame, &command);
}

static void assert_answer(const cycleiq_cmd_rx_t *rx, uint8_t seq,
                          uint8_t result) {
  cycleiq_state_t state = {.gear = 3u, .cmd_seq = 99u, .cmd_result = 9u};
  cycleiq_cmd_rx_answer(rx, &state);
  assert(state.cmd_seq == seq && state.cmd_result == result);
  assert(state.gear == 3u);
}

static void test_esc_answers_new_commands_and_repeats_the_answer(void) {
  cycleiq_cmd_rx_t rx;
  cycleiq_cmd_rx_init(&rx);
  assert_answer(&rx, 0u, 0u);

  const cycleiq_frame_t frame =
      command_frame(7u, CYCLEIQ_COMMAND_SET_MODE, CYCLEIQ_ASSIST_MODE_TORQUE);
  cycleiq_command_t command;
  assert(cycleiq_cmd_rx_accept(&rx, &frame, &command) == CYCLEIQ_CMD_RX_NEW);
  assert(command.seq == 7u && command.cmd == CYCLEIQ_COMMAND_SET_MODE);
  assert(command.arg == CYCLEIQ_ASSIST_MODE_TORQUE);

  /* Not echoed without its result, but a resend is already a duplicate. */
  assert_answer(&rx, 0u, 0u);
  assert(accept_seq(&rx, 7u) == CYCLEIQ_CMD_RX_DUPLICATE);
  assert(cycleiq_cmd_rx_report(&rx, AT_LIMIT));
  assert_answer(&rx, 7u, AT_LIMIT);
  assert(accept_seq(&rx, 7u) == CYCLEIQ_CMD_RX_DUPLICATE);
  assert_answer(&rx, 7u, AT_LIMIT);

  /* The same command with another number, lower or higher, is another press. */
  assert(accept_seq(&rx, 1u) == CYCLEIQ_CMD_RX_NEW);
  assert_answer(&rx, 7u, AT_LIMIT);
  assert(cycleiq_cmd_rx_report(&rx, APPLIED));
  assert_answer(&rx, 1u, APPLIED);
}

static void test_esc_refuses_impossible_results(void) {
  cycleiq_cmd_rx_t rx;
  cycleiq_cmd_rx_init(&rx);
  assert(!cycleiq_cmd_rx_report(&rx, APPLIED)); /* no command */
  assert_answer(&rx, 0u, 0u);

  assert(accept_seq(&rx, 1u) == CYCLEIQ_CMD_RX_NEW);
  assert(!cycleiq_cmd_rx_report(&rx, CYCLEIQ_COMMAND_RESULT_NONE));
  assert(!cycleiq_cmd_rx_report(&rx, 16u));
  assert_answer(&rx, 0u, 0u);
  assert(cycleiq_cmd_rx_report(&rx, 15u));
  assert(!cycleiq_cmd_rx_report(&rx, APPLIED)); /* already answered */
  assert_answer(&rx, 1u, 15u);
}

static void test_esc_ignores_other_frames(void) {
  cycleiq_cmd_rx_t rx;
  cycleiq_cmd_rx_init(&rx);
  cycleiq_frame_t seq_zero = command_frame(1u, GEAR_UP, 0u);
  seq_zero.data[0] = 0u;
  cycleiq_frame_t short_command = command_frame(1u, GEAR_UP, 0u);
  short_command.len = 7u;
  const cycleiq_frame_t state = state_frame(1u, APPLIED);
  const cycleiq_frame_t *const others[] = {&seq_zero, &short_command, &state,
                                           NULL};
  for (size_t i = 0u; i < sizeof(others) / sizeof(others[0]); i++) {
    cycleiq_command_t command;
    assert(cycleiq_cmd_rx_accept(&rx, others[i], &command) ==
           CYCLEIQ_CMD_RX_NOT_A_COMMAND);
  }
  assert(accept_seq(&rx, 1u) == CYCLEIQ_CMD_RX_NEW);
}

static void test_esc_reboot_treats_the_next_number_as_new(void) {
  cycleiq_cmd_rx_t rx;
  cycleiq_cmd_rx_init(&rx);
  assert(accept_seq(&rx, 7u) == CYCLEIQ_CMD_RX_NEW);
  assert(cycleiq_cmd_rx_report(&rx, APPLIED));

  cycleiq_cmd_rx_init(&rx);
  assert_answer(&rx, 0u, 0u);
  assert(accept_seq(&rx, 7u) == CYCLEIQ_CMD_RX_NEW);
}

/* Both sides, on a bus that loses frames */

/* Five gear-ups. Of each command's exchanges, the first `lost` lose the command
 * frame or its answer. Returns the gear the ESC ends up in. */
static unsigned ride_five_gears_up(uint32_t t0, unsigned lost,
                                   bool lose_answers) {
  cycleiq_cmd_tx_t tx;
  cycleiq_cmd_rx_t rx;
  cycleiq_cmd_tx_init(&tx);
  cycleiq_cmd_rx_init(&rx);
  for (int i = 0; i < 5; i++) {
    assert(cycleiq_cmd_tx_submit(&tx, GEAR_UP, 0u));
  }

  unsigned gear = 0u;
  unsigned answered_count = 0u;
  unsigned exchanges = 0u;
  for (uint32_t ms = 0u; ms < 4000u; ms += 10u) {
    cycleiq_frame_t frame;
    cycleiq_command_t command;
    const cycleiq_cmd_tx_event_t event =
        cycleiq_cmd_tx_poll(&tx, t0 + ms, &frame, &command);
    assert(event != CYCLEIQ_CMD_TX_TIMED_OUT);
    if (event == CYCLEIQ_CMD_TX_NOTHING) {
      continue;
    }

    const bool loses = exchanges++ < lost;
    if (loses && !lose_answers) {
      continue;
    }
    if (cycleiq_cmd_rx_accept(&rx, &frame, &command) == CYCLEIQ_CMD_RX_NEW) {
      gear++;
      assert(cycleiq_cmd_rx_report(&rx, APPLIED));
    }
    if (loses) {
      continue;
    }
    cycleiq_state_t state = {.power_state = CYCLEIQ_POWER_STATE_READY};
    uint8_t result;
    cycleiq_cmd_rx_answer(&rx, &state);
    assert(cycleiq_build_state(&frame, &state));
    assert(cycleiq_cmd_tx_receive(&tx, &frame, &command, &result));
    assert(result == APPLIED);
    answered_count++;
    exchanges = 0u;
  }
  assert(answered_count == 5u);
  return gear;
}

static void test_lost_frames_neither_lose_nor_double_a_gear(uint32_t t0) {
  for (unsigned lost = 0u; lost <= 5u; lost++) {
    assert(ride_five_gears_up(t0, lost, false) == 5u);
    assert(ride_five_gears_up(t0, lost, true) == 5u);
  }
}

int main(void) {
  for (size_t i = 0u; i < STARTS; i++) {
    const uint32_t t0 = starts_ms[i];
    test_burst_goes_out_in_order_one_at_a_time(t0);
    test_full_queue_refuses_until_an_answer(t0);
    test_gives_up_after_5_resends(t0);
    test_only_its_own_number_answers(t0);
    test_numbers_wrap_from_255_to_1(t0);
    test_reset_sends_nothing_until_the_next_press(t0);
    test_skips_the_number_the_esc_has(t0);
    test_lost_frames_neither_lose_nor_double_a_gear(t0);
  }
  test_esc_answers_new_commands_and_repeats_the_answer();
  test_esc_refuses_impossible_results();
  test_esc_ignores_other_frames();
  test_esc_reboot_treats_the_next_number_as_new();
  return 0;
}
