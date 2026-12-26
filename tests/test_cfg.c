#include "cycleiq_link.h"

#include <assert.h>
#include <stddef.h>

/* Every timeline starts here and is run from both, so that each one also
 * crosses the wrap-around of now_ms. */
static const uint32_t starts_ms[] = {0u, UINT32_MAX - 250u};
#define STARTS (sizeof(starts_ms) / sizeof(starts_ms[0]))

#define REQ_READ CYCLEIQ_CONFIG_REQUEST_OP_READ
#define REQ_WRITE CYCLEIQ_CONFIG_REQUEST_OP_WRITE
#define REQ_DESCRIBE CYCLEIQ_CONFIG_REQUEST_OP_DESCRIBE
#define RSP_READ CYCLEIQ_CONFIG_RESPONSE_OP_READ
#define RSP_WRITE CYCLEIQ_CONFIG_RESPONSE_OP_WRITE
#define RSP_META CYCLEIQ_CONFIG_RESPONSE_OP_DESC_META
#define RSP_MIN CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MIN
#define RSP_MAX CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MAX
#define OK CYCLEIQ_CONFIG_STATUS_OK
#define UNKNOWN_ID CYCLEIQ_CONFIG_STATUS_UNKNOWN_ID
#define STORE_FAILED CYCLEIQ_CONFIG_STATUS_STORE_FAILED

/* What the ESC answers in these tests, unless a test says otherwise. */
static const cycleiq_config_response_t esc_values = {
    .read_value = -70000,
    .write_value = 250,
    .kind = CYCLEIQ_CONFIG_KIND_ENUM,
    .decimals = 1u,
    .unit = CYCLEIQ_CONFIG_UNIT_KM_H,
    .flags = CYCLEIQ_CONFIG_FLAG_STANDSTILL_ONLY,
    .min = -5,
    .max = 450,
};

static cycleiq_frame_t response_frame(cycleiq_config_response_op_t op,
                                      uint8_t txn, uint16_t param_id,
                                      uint8_t status) {
  cycleiq_config_response_t response = esc_values;
  response.op = op;
  response.txn = txn;
  response.param_id = param_id;
  response.status = status;
  cycleiq_frame_t frame;
  assert(cycleiq_build_config_response(&frame, &response));
  return frame;
}

static void assert_description(const cycleiq_config_response_t *response) {
  assert(response->op == RSP_META && response->status == OK);
  assert(response->kind == esc_values.kind);
  assert(response->decimals == esc_values.decimals);
  assert(response->unit == esc_values.unit);
  assert(response->flags == esc_values.flags);
  assert(response->min == esc_values.min && response->max == esc_values.max);
}

/* Display */

static void assert_nothing(cycleiq_cfg_client_t *client, uint32_t now_ms) {
  cycleiq_frame_t frame;
  cycleiq_config_request_t timed_out;
  assert(cycleiq_cfg_client_poll(client, now_ms, &frame, &timed_out) ==
         CYCLEIQ_CFG_CLIENT_NOTHING);
}

static cycleiq_config_request_t assert_sends(cycleiq_cfg_client_t *client,
                                             uint32_t now_ms) {
  cycleiq_frame_t frame;
  cycleiq_config_request_t timed_out;
  cycleiq_config_request_t sent = {.value = 0};
  assert(cycleiq_cfg_client_poll(client, now_ms, &frame, &timed_out) ==
         CYCLEIQ_CFG_CLIENT_SEND);
  assert(cycleiq_read_config_request(&frame, &sent));
  return sent;
}

static cycleiq_config_request_t assert_times_out(cycleiq_cfg_client_t *client,
                                                 uint32_t now_ms) {
  cycleiq_frame_t frame;
  cycleiq_config_request_t timed_out;
  assert(cycleiq_cfg_client_poll(client, now_ms, &frame, &timed_out) ==
         CYCLEIQ_CFG_CLIENT_TIMED_OUT);
  return timed_out;
}

static cycleiq_cfg_client_rx_event_t
receive(cycleiq_cfg_client_t *client, cycleiq_config_response_op_t op,
        uint8_t txn, uint16_t param_id, uint8_t status,
        cycleiq_config_response_t *response) {
  const cycleiq_frame_t frame = response_frame(op, txn, param_id, status);
  return cycleiq_cfg_client_receive(client, &frame, response);
}

static bool answers(cycleiq_cfg_client_t *client,
                    cycleiq_config_response_op_t op, uint8_t txn,
                    uint16_t param_id) {
  cycleiq_config_response_t response;
  return receive(client, op, txn, param_id, OK, &response) ==
         CYCLEIQ_CFG_CLIENT_RX_ANSWERED;
}

static void test_read_and_write(uint32_t t0) {
  cycleiq_cfg_client_t client;
  cycleiq_config_response_t response;
  cycleiq_cfg_client_init(&client);
  assert_nothing(&client, t0);

  assert(cycleiq_cfg_client_read(&client, 7u));
  cycleiq_config_request_t sent = assert_sends(&client, t0);
  assert(sent.op == REQ_READ && sent.txn == 1u && sent.param_id == 7u);
  assert(receive(&client, RSP_READ, 1u, 7u, OK, &response) ==
         CYCLEIQ_CFG_CLIENT_RX_ANSWERED);
  assert(response.op == RSP_READ && response.param_id == 7u);
  assert(response.status == OK && response.read_value == -70000);
  assert_nothing(&client, t0 + 200u);

  assert(cycleiq_cfg_client_write(&client, 0xFFFFu, INT32_MIN));
  sent = assert_sends(&client, t0 + 200u);
  assert(sent.op == REQ_WRITE && sent.txn == 2u && sent.param_id == 0xFFFFu);
  assert(sent.value == INT32_MIN);
  assert(receive(&client, RSP_WRITE, 2u, 0xFFFFu,
                 CYCLEIQ_CONFIG_STATUS_OUT_OF_RANGE,
                 &response) == CYCLEIQ_CFG_CLIENT_RX_ANSWERED);
  assert(response.op == RSP_WRITE && response.write_value == 250);
  assert(response.status == CYCLEIQ_CONFIG_STATUS_OUT_OF_RANGE);
  assert_nothing(&client, t0 + 400u);
}

static void test_one_transaction_at_a_time(uint32_t t0) {
  cycleiq_cfg_client_t client;
  cycleiq_cfg_client_init(&client);
  assert(cycleiq_cfg_client_write(&client, 7u, 5));
  for (int sent = 0; sent < 2; sent++) {
    assert(!cycleiq_cfg_client_read(&client, 8u));
    assert(!cycleiq_cfg_client_write(&client, 8u, 6));
    assert(!cycleiq_cfg_client_describe(&client, 8u));
    const cycleiq_config_request_t request =
        assert_sends(&client, t0 + (uint32_t)sent * 200u);
    assert(request.op == REQ_WRITE && request.txn == 1u);
    assert(request.param_id == 7u && request.value == 5);
  }
  assert(answers(&client, RSP_WRITE, 1u, 7u));
  assert(cycleiq_cfg_client_read(&client, 8u));
}

static void test_times_out_after_3_resends(uint32_t t0) {
  cycleiq_cfg_client_t client;
  cycleiq_cfg_client_init(&client);
  assert(cycleiq_cfg_client_write(&client, 7u, 5));
  for (uint32_t ms = 0u; ms < 800u; ms++) {
    if (ms % 200u == 0u) {
      const cycleiq_config_request_t sent = assert_sends(&client, t0 + ms);
      assert(sent.op == REQ_WRITE && sent.txn == 1u);
      assert(sent.param_id == 7u && sent.value == 5);
    } else {
      assert_nothing(&client, t0 + ms);
    }
  }
  const cycleiq_config_request_t timed_out =
      assert_times_out(&client, t0 + 800u);
  assert(timed_out.op == REQ_WRITE && timed_out.txn == 1u);
  assert(timed_out.param_id == 7u && timed_out.value == 5);
  assert_nothing(&client, t0 + 1000u);
  assert(!answers(&client, RSP_WRITE, 1u, 7u));

  /* The next one has all its sends, and a late answer isn't taken for its. */
  assert(cycleiq_cfg_client_write(&client, 7u, 5));
  for (uint32_t ms = 1000u; ms < 1800u; ms += 200u) {
    assert(assert_sends(&client, t0 + ms).txn == 2u);
    assert(!answers(&client, RSP_WRITE, 1u, 7u));
  }
  assert(answers(&client, RSP_WRITE, 2u, 7u)); /* just in time */
  assert_nothing(&client, t0 + 1800u);
}

static void test_txn_wraps_from_15_to_1(uint32_t t0) {
  cycleiq_cfg_client_t client;
  cycleiq_cfg_client_init(&client);
  for (uint32_t i = 0u; i < 40u; i++) {
    const uint8_t txn = (uint8_t)(i % 15u + 1u);
    assert(cycleiq_cfg_client_read(&client, 7u));
    assert(assert_sends(&client, t0 + i).txn == txn);
    assert(answers(&client, RSP_READ, txn, 7u));
  }
}

static void test_other_frames_dont_answer(uint32_t t0) {
  cycleiq_cfg_client_t client;
  cycleiq_config_response_t response = {.param_id = 99u};
  cycleiq_cfg_client_init(&client);
  assert(!answers(&client, RSP_READ, 1u, 7u));
  assert(cycleiq_cfg_client_read(&client, 7u));
  assert(!answers(&client, RSP_READ, 1u, 7u)); /* not sent yet */
  assert_sends(&client, t0);

  assert(!answers(&client, RSP_READ, 0u, 7u));
  assert(!answers(&client, RSP_READ, 2u, 7u));
  assert(!answers(&client, RSP_READ, 1u, 8u));
  assert(!answers(&client, RSP_WRITE, 1u, 7u));
  assert(!answers(&client, RSP_META, 1u, 7u));

  cycleiq_frame_t malformed = response_frame(RSP_READ, 1u, 7u, OK);
  malformed.len = 7u;
  assert(cycleiq_cfg_client_receive(&client, &malformed, &response) ==
         CYCLEIQ_CFG_CLIENT_RX_NOTHING);
  assert(cycleiq_cfg_client_receive(&client, NULL, &response) ==
         CYCLEIQ_CFG_CLIENT_RX_NOTHING);
  assert(response.param_id == 99u);

  assert(answers(&client, RSP_READ, 1u, 7u));
  assert(!answers(&client, RSP_READ, 1u, 7u)); /* the answer to a resend */
}

static void test_describe_needs_all_three_in_any_order(uint32_t t0) {
  static const cycleiq_config_response_op_t orders[][3] = {
      {RSP_META, RSP_MIN, RSP_MAX}, {RSP_META, RSP_MAX, RSP_MIN},
      {RSP_MIN, RSP_META, RSP_MAX}, {RSP_MIN, RSP_MAX, RSP_META},
      {RSP_MAX, RSP_META, RSP_MIN}, {RSP_MAX, RSP_MIN, RSP_META},
  };
  for (size_t i = 0u; i < sizeof(orders) / sizeof(orders[0]); i++) {
    cycleiq_cfg_client_t client;
    cycleiq_config_response_t response;
    cycleiq_cfg_client_init(&client);
    assert(cycleiq_cfg_client_describe(&client, 7u));
    const cycleiq_config_request_t sent = assert_sends(&client, t0);
    assert(sent.op == REQ_DESCRIBE && sent.txn == 1u && sent.param_id == 7u);

    assert(!answers(&client, orders[i][0], 1u, 7u));
    assert(!answers(&client, orders[i][0], 1u, 7u));
    assert(!answers(&client, orders[i][1], 1u, 7u));
    assert(!answers(&client, orders[i][2], 2u, 7u));
    assert(!answers(&client, RSP_READ, 1u, 7u));
    assert(receive(&client, orders[i][2], 1u, 7u, OK, &response) ==
           CYCLEIQ_CFG_CLIENT_RX_ANSWERED);
    assert(response.txn == 1u && response.param_id == 7u);
    assert_description(&response);
  }
}

static void test_describe_parts_dont_carry_over(uint32_t t0) {
  cycleiq_cfg_client_t client;
  cycleiq_cfg_client_init(&client);
  assert(cycleiq_cfg_client_describe(&client, 7u));
  assert_sends(&client, t0);
  assert(!answers(&client, RSP_META, 1u, 7u));
  assert(!answers(&client, RSP_MIN, 1u, 7u));
  cycleiq_cfg_client_reset(&client);

  assert(cycleiq_cfg_client_describe(&client, 7u));
  assert_sends(&client, t0);
  assert(!answers(&client, RSP_MAX, 2u, 7u));
  assert(!answers(&client, RSP_META, 2u, 7u));
  assert(answers(&client, RSP_MIN, 2u, 7u));
}

static void test_describe_with_an_error_is_meta_alone(uint32_t t0) {
  cycleiq_cfg_client_t client;
  cycleiq_config_response_t response;
  cycleiq_cfg_client_init(&client);
  assert(cycleiq_cfg_client_describe(&client, 7u));
  assert_sends(&client, t0);
  assert(receive(&client, RSP_META, 1u, 7u, UNKNOWN_ID, &response) ==
         CYCLEIQ_CFG_CLIENT_RX_ANSWERED);
  assert(response.op == RSP_META && response.status == UNKNOWN_ID);
  assert_nothing(&client, t0 + 200u);
}

static void test_store_failed_leaves_the_transaction(uint32_t t0) {
  cycleiq_cfg_client_t client;
  cycleiq_config_response_t response;
  cycleiq_cfg_client_init(&client);
  assert(receive(&client, RSP_WRITE, 0u, 7u, STORE_FAILED, &response) ==
         CYCLEIQ_CFG_CLIENT_RX_STORE_FAILED);
  assert(response.param_id == 7u && response.status == STORE_FAILED);

  /* Even for the parameter that is being written. */
  assert(cycleiq_cfg_client_write(&client, 7u, 5));
  assert_sends(&client, t0);
  assert(receive(&client, RSP_WRITE, 0u, 7u, STORE_FAILED, &response) ==
         CYCLEIQ_CFG_CLIENT_RX_STORE_FAILED);
  assert(assert_sends(&client, t0 + 200u).txn == 1u);
  assert(answers(&client, RSP_WRITE, 1u, 7u));

  /* Nothing else is sent unasked. */
  assert(receive(&client, RSP_WRITE, 0u, 7u, OK, &response) ==
         CYCLEIQ_CFG_CLIENT_RX_NOTHING);
  assert(receive(&client, RSP_READ, 0u, 7u, STORE_FAILED, &response) ==
         CYCLEIQ_CFG_CLIENT_RX_NOTHING);
}

static void test_reset_drops_the_transaction(uint32_t t0) {
  cycleiq_cfg_client_t client;
  cycleiq_cfg_client_init(&client);
  assert(cycleiq_cfg_client_read(&client, 7u));
  assert_sends(&client, t0);
  cycleiq_cfg_client_reset(&client);
  for (uint32_t ms = 0u; ms < 1000u; ms++) {
    assert_nothing(&client, t0 + ms);
  }
  assert(!answers(&client, RSP_READ, 1u, 7u));

  /* Numbered on, or the late response would answer this one. */
  assert(cycleiq_cfg_client_read(&client, 7u));
  assert(assert_sends(&client, t0 + 1000u).txn == 2u);
  assert(!answers(&client, RSP_READ, 1u, 7u));
  assert(answers(&client, RSP_READ, 2u, 7u));
}

/* ESC */

static cycleiq_cfg_server_event_t
accept_request(cycleiq_cfg_server_t *server, cycleiq_config_request_op_t op,
               uint8_t txn, uint16_t param_id, int32_t value,
               cycleiq_config_request_t *request) {
  const cycleiq_config_request_t sent = {
      .op = op, .txn = txn, .param_id = param_id, .value = value};
  cycleiq_frame_t frame;
  assert(cycleiq_build_config_request(&frame, &sent));
  return cycleiq_cfg_server_accept(server, &frame, request);
}

static void assert_gives_out(cycleiq_cfg_server_t *server,
                             cycleiq_config_response_op_t op, uint8_t txn,
                             uint16_t param_id, uint8_t status) {
  const cycleiq_frame_t expected = response_frame(op, txn, param_id, status);
  cycleiq_frame_t frame;
  assert(cycleiq_cfg_server_poll(server, &frame));
  assert(frame.id == expected.id && frame.len == expected.len);
  for (size_t i = 0u; i < expected.len; i++) {
    assert(frame.data[i] == expected.data[i]);
  }
}

static void assert_gives_out_nothing(cycleiq_cfg_server_t *server) {
  cycleiq_frame_t frame;
  assert(!cycleiq_cfg_server_poll(server, &frame));
}

static void test_esc_answers_and_repeats_each_op(void) {
  static const struct {
    cycleiq_config_request_op_t op;
    uint8_t status;
    size_t frames;
    cycleiq_config_response_op_t ops[3];
  } cases[] = {
      {REQ_READ, OK, 1u, {RSP_READ}},
      {REQ_READ, UNKNOWN_ID, 1u, {RSP_READ}},
      {REQ_WRITE, OK, 1u, {RSP_WRITE}},
      {REQ_WRITE, CYCLEIQ_CONFIG_STATUS_NOT_NOW, 1u, {RSP_WRITE}},
      {REQ_DESCRIBE, OK, 3u, {RSP_META, RSP_MIN, RSP_MAX}},
      {REQ_DESCRIBE, UNKNOWN_ID, 1u, {RSP_META}},
  };
  cycleiq_cfg_server_t server;
  cycleiq_cfg_server_init(&server);
  for (size_t i = 0u; i < sizeof(cases) / sizeof(cases[0]); i++) {
    const cycleiq_config_request_op_t op = cases[i].op;
    const uint8_t txn = (uint8_t)(i + 1u);
    const int32_t value = op == REQ_WRITE ? -9 : 0;
    cycleiq_config_request_t request;
    assert(accept_request(&server, op, txn, 7u, value, &request) ==
           CYCLEIQ_CFG_SERVER_NEW);
    assert(request.op == op && request.txn == txn);
    assert(request.param_id == 7u && request.value == value);
    assert_gives_out_nothing(&server);

    cycleiq_config_response_t response = esc_values;
    response.status = cases[i].status;
    assert(cycleiq_cfg_server_answer(&server, &request, &response));
    for (int times = 0; times < 3; times++) {
      for (size_t f = 0u; f < cases[i].frames; f++) {
        assert_gives_out(&server, cases[i].ops[f], txn, 7u, cases[i].status);
      }
      assert_gives_out_nothing(&server);
      assert(accept_request(&server, op, txn, 7u, value, &request) ==
             CYCLEIQ_CFG_SERVER_DUPLICATE);
    }
  }
}

static void test_esc_duplicate_is_the_same_in_every_field(void) {
  static const cycleiq_config_request_t others[] = {
      {.op = REQ_WRITE, .txn = 2u, .param_id = 7u, .value = 0},
      {.op = REQ_READ, .txn = 1u, .param_id = 7u, .value = 0},
      {.op = REQ_WRITE, .txn = 1u, .param_id = 8u, .value = 0},
      {.op = REQ_WRITE, .txn = 1u, .param_id = 7u, .value = 1},
  };
  for (size_t i = 0u; i < sizeof(others) / sizeof(others[0]); i++) {
    cycleiq_cfg_server_t server;
    cycleiq_config_request_t request;
    cycleiq_cfg_server_init(&server);
    assert(accept_request(&server, REQ_WRITE, 1u, 7u, 0, &request) ==
           CYCLEIQ_CFG_SERVER_NEW);
    assert(accept_request(&server, REQ_WRITE, 1u, 7u, 0, &request) ==
           CYCLEIQ_CFG_SERVER_DUPLICATE);
    assert(accept_request(&server, others[i].op, others[i].txn,
                          others[i].param_id, others[i].value,
                          &request) == CYCLEIQ_CFG_SERVER_NEW);
    /* Only the last one is remembered. */
    assert(accept_request(&server, REQ_WRITE, 1u, 7u, 0, &request) ==
           CYCLEIQ_CFG_SERVER_NEW);
  }
}

static void test_esc_new_request_drops_the_rest_of_the_answer(void) {
  cycleiq_cfg_server_t server;
  cycleiq_config_request_t request;
  cycleiq_cfg_server_init(&server);
  accept_request(&server, REQ_DESCRIBE, 1u, 7u, 0, &request);
  assert(cycleiq_cfg_server_answer(&server, &request, &esc_values));
  assert_gives_out(&server, RSP_META, 1u, 7u, OK);

  /* A duplicate starts the answer over. */
  assert(accept_request(&server, REQ_DESCRIBE, 1u, 7u, 0, &request) ==
         CYCLEIQ_CFG_SERVER_DUPLICATE);
  assert_gives_out(&server, RSP_META, 1u, 7u, OK);
  assert_gives_out(&server, RSP_MIN, 1u, 7u, OK);

  assert(accept_request(&server, REQ_READ, 2u, 8u, 0, &request) ==
         CYCLEIQ_CFG_SERVER_NEW);
  assert_gives_out_nothing(&server);
  assert(cycleiq_cfg_server_answer(&server, &request, &esc_values));
  assert_gives_out(&server, RSP_READ, 2u, 8u, OK);
  assert_gives_out_nothing(&server);
}

static void test_esc_refuses_impossible_answers(void) {
  cycleiq_cfg_server_t server;
  cycleiq_config_request_t old = {.op = REQ_READ};
  cycleiq_config_request_t request;
  cycleiq_cfg_server_init(&server);
  assert(!cycleiq_cfg_server_answer(&server, &old, &esc_values));

  /* Too late: it would be sent as the value of another parameter. */
  accept_request(&server, REQ_READ, 1u, 7u, 0, &old);
  accept_request(&server, REQ_READ, 2u, 8u, 0, &request);
  assert(!cycleiq_cfg_server_answer(&server, &old, &esc_values));
  assert_gives_out_nothing(&server);
  assert(cycleiq_cfg_server_answer(&server, &request, &esc_values));
  assert(!cycleiq_cfg_server_answer(&server, &request, &esc_values));

  accept_request(&server, REQ_DESCRIBE, 3u, 7u, 0, &request);
  cycleiq_config_response_t response = esc_values;
  response.decimals = 7u;
  assert(!cycleiq_cfg_server_answer(&server, &request, &response));
  assert_gives_out_nothing(&server);
  assert(cycleiq_cfg_server_answer(&server, &request, &esc_values));
  assert_gives_out(&server, RSP_META, 3u, 7u, OK);
}

static void test_esc_answers_a_request_resent_before_its_answer(void) {
  cycleiq_cfg_server_t server;
  cycleiq_config_request_t request;
  cycleiq_config_request_t unwritten;
  cycleiq_cfg_server_init(&server);
  accept_request(&server, REQ_READ, 1u, 7u, 0, &request);
  assert(accept_request(&server, REQ_READ, 1u, 7u, 0, &unwritten) ==
         CYCLEIQ_CFG_SERVER_DUPLICATE);
  assert_gives_out_nothing(&server);
  assert(cycleiq_cfg_server_answer(&server, &request, &esc_values));
  assert_gives_out(&server, RSP_READ, 1u, 7u, OK);
  assert_gives_out_nothing(&server);
}

static void test_esc_ignores_other_frames(void) {
  cycleiq_cfg_server_t server;
  cycleiq_config_request_t request;
  cycleiq_cfg_server_init(&server);
  accept_request(&server, REQ_READ, 1u, 7u, 0, &request);
  assert(cycleiq_cfg_server_answer(&server, &request, &esc_values));
  assert_gives_out(&server, RSP_READ, 1u, 7u, OK);

  const cycleiq_config_request_t same = {
      .op = REQ_READ, .txn = 1u, .param_id = 7u};
  cycleiq_frame_t malformed;
  assert(cycleiq_build_config_request(&malformed, &same));
  malformed.len = 7u;
  const cycleiq_frame_t response = response_frame(RSP_READ, 1u, 7u, OK);
  const cycleiq_frame_t *const others[] = {&malformed, &response, NULL};
  for (size_t i = 0u; i < sizeof(others) / sizeof(others[0]); i++) {
    assert(cycleiq_cfg_server_accept(&server, others[i], &request) ==
           CYCLEIQ_CFG_SERVER_NOT_A_REQUEST);
    assert_gives_out_nothing(&server);
  }
}

static void test_esc_reboot_forgets_the_last_request(void) {
  cycleiq_cfg_server_t server;
  cycleiq_config_request_t request;
  cycleiq_cfg_server_init(&server);
  accept_request(&server, REQ_WRITE, 1u, 7u, 5, &request);
  assert(cycleiq_cfg_server_answer(&server, &request, &esc_values));
  cycleiq_cfg_server_init(&server);
  assert_gives_out_nothing(&server);
  assert(accept_request(&server, REQ_WRITE, 1u, 7u, 5, &request) ==
         CYCLEIQ_CFG_SERVER_NEW);
}

/* Both sides, on a bus that loses frames */

/* Runs the client's transaction to its end. The bus loses the frames whose bit
 * in `lost` is set, counted from the first one in either direction. Returns how
 * often the ESC handled the request. */
static unsigned run_transaction(cycleiq_cfg_client_t *client, uint32_t t0,
                                uint32_t lost, bool *answered,
                                cycleiq_config_response_t *response) {
  cycleiq_cfg_server_t server;
  cycleiq_cfg_server_init(&server);
  unsigned handled = 0u;
  *answered = false;
  for (uint32_t ms = 0u; ms < 1000u; ms += 10u) {
    cycleiq_frame_t frame;
    cycleiq_config_request_t request;
    const cycleiq_cfg_client_event_t event =
        cycleiq_cfg_client_poll(client, t0 + ms, &frame, &request);
    if (event == CYCLEIQ_CFG_CLIENT_TIMED_OUT) {
      assert(!*answered);
      return handled;
    }
    if (event == CYCLEIQ_CFG_CLIENT_SEND) {
      const bool loses = (lost & 1u) != 0u;
      lost >>= 1;
      if (!loses && cycleiq_cfg_server_accept(&server, &frame, &request) ==
                        CYCLEIQ_CFG_SERVER_NEW) {
        handled++;
        assert(cycleiq_cfg_server_answer(&server, &request, &esc_values));
      }
    }
    if (cycleiq_cfg_server_poll(&server, &frame)) {
      const bool loses = (lost & 1u) != 0u;
      lost >>= 1;
      if (!loses && cycleiq_cfg_client_receive(client, &frame, response) ==
                        CYCLEIQ_CFG_CLIENT_RX_ANSWERED) {
        assert(!*answered);
        *answered = true;
      }
    }
  }
  assert(*answered);
  return handled;
}

static void test_lost_response_is_not_applied_again(uint32_t t0) {
  /* Frames: request, response, request, response, and so on. */
  static const struct {
    uint32_t lost;
    unsigned applied;
    bool answered;
  } cases[] = {
      {0x00u, 1u, true},  /* none */
      {0x02u, 1u, true},  /* the response */
      {0x2Au, 1u, true},  /* three responses */
      {0xAAu, 1u, false}, /* every response */
      {0x07u, 1u, true},  /* three requests */
      {0x0Fu, 0u, false}, /* every request */
  };
  for (size_t i = 0u; i < sizeof(cases) / sizeof(cases[0]); i++) {
    cycleiq_cfg_client_t client;
    cycleiq_config_response_t response;
    bool answered;
    cycleiq_cfg_client_init(&client);
    assert(cycleiq_cfg_client_write(&client, 7u, 250));
    assert(run_transaction(&client, t0, cases[i].lost, &answered, &response) ==
           cases[i].applied);
    assert(answered == cases[i].answered);
    if (answered) {
      assert(response.status == OK && response.write_value == 250);
    }
  }
}

static void test_describe_survives_a_lost_frame(uint32_t t0) {
  /* Request, META, MIN, MAX: any of them lost, the middle one included. */
  for (uint32_t lost = 0u; lost < 16u; lost++) {
    cycleiq_cfg_client_t client;
    cycleiq_config_response_t response;
    bool answered;
    cycleiq_cfg_client_init(&client);
    assert(cycleiq_cfg_client_describe(&client, 7u));
    const unsigned handled =
        run_transaction(&client, t0, lost, &answered, &response);
    if (lost == 15u) { /* no request arrives */
      assert(handled == 0u && !answered);
      continue;
    }
    assert(handled == 1u && answered);
    assert_description(&response);
  }
}

int main(void) {
  for (size_t i = 0u; i < STARTS; i++) {
    const uint32_t t0 = starts_ms[i];
    test_read_and_write(t0);
    test_one_transaction_at_a_time(t0);
    test_times_out_after_3_resends(t0);
    test_txn_wraps_from_15_to_1(t0);
    test_other_frames_dont_answer(t0);
    test_describe_needs_all_three_in_any_order(t0);
    test_describe_parts_dont_carry_over(t0);
    test_describe_with_an_error_is_meta_alone(t0);
    test_store_failed_leaves_the_transaction(t0);
    test_reset_drops_the_transaction(t0);
    test_lost_response_is_not_applied_again(t0);
    test_describe_survives_a_lost_frame(t0);
  }
  test_esc_answers_and_repeats_each_op();
  test_esc_duplicate_is_the_same_in_every_field();
  test_esc_new_request_drops_the_rest_of_the_answer();
  test_esc_refuses_impossible_answers();
  test_esc_answers_a_request_resent_before_its_answer();
  test_esc_ignores_other_frames();
  test_esc_reboot_forgets_the_last_request();
  return 0;
}
