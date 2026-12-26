#include "cycleiq_link.h"

#include <stddef.h>
#include <string.h>

#include "cycleiq_time.h"

#define RESEND_MS 200u
#define MAX_SENDS 4u /* the first one and 3 resends */
#define TXN_MAX 15u

static uint8_t op_bit(cycleiq_config_response_op_t op) {
  return (uint8_t)(1u << (unsigned)op);
}

/* The response ops that make up an answer with status OK. With any other
 * status, the first one is the whole answer. */
static uint8_t answer_ops(cycleiq_config_request_op_t op) {
  switch (op) {
  case CYCLEIQ_CONFIG_REQUEST_OP_READ:
    return op_bit(CYCLEIQ_CONFIG_RESPONSE_OP_READ);
  case CYCLEIQ_CONFIG_REQUEST_OP_WRITE:
    return op_bit(CYCLEIQ_CONFIG_RESPONSE_OP_WRITE);
  case CYCLEIQ_CONFIG_REQUEST_OP_DESCRIBE:
    return (uint8_t)(op_bit(CYCLEIQ_CONFIG_RESPONSE_OP_DESC_META) |
                     op_bit(CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MIN) |
                     op_bit(CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MAX));
  }
  return 0u; /* can't happen: the enum is closed */
}

/* Display */

static bool start(cycleiq_cfg_client_t *client, cycleiq_config_request_op_t op,
                  uint16_t param_id, int32_t value) {
  if (client->busy) {
    return false;
  }
  const uint8_t txn = (uint8_t)(client->request.txn % TXN_MAX + 1u);
  client->request = (cycleiq_config_request_t){
      .op = op, .txn = txn, .param_id = param_id, .value = value};
  client->busy = true;
  client->sends = 0u;
  client->received_ops = 0u;
  memset(&client->answer, 0, sizeof(client->answer));
  return true;
}

void cycleiq_cfg_client_init(cycleiq_cfg_client_t *client) {
  memset(client, 0, sizeof(*client));
}

void cycleiq_cfg_client_reset(cycleiq_cfg_client_t *client) {
  /* Keeps the last txn: a late response must not answer the next request. */
  client->busy = false;
}

bool cycleiq_cfg_client_read(cycleiq_cfg_client_t *client, uint16_t param_id) {
  return start(client, CYCLEIQ_CONFIG_REQUEST_OP_READ, param_id, 0);
}

bool cycleiq_cfg_client_write(cycleiq_cfg_client_t *client, uint16_t param_id,
                              int32_t value) {
  return start(client, CYCLEIQ_CONFIG_REQUEST_OP_WRITE, param_id, value);
}

bool cycleiq_cfg_client_describe(cycleiq_cfg_client_t *client,
                                 uint16_t param_id) {
  return start(client, CYCLEIQ_CONFIG_REQUEST_OP_DESCRIBE, param_id, 0);
}

cycleiq_cfg_client_event_t
cycleiq_cfg_client_poll(cycleiq_cfg_client_t *client, uint32_t now_ms,
                        cycleiq_frame_t *frame,
                        cycleiq_config_request_t *timed_out) {
  if (!client->busy) {
    return CYCLEIQ_CFG_CLIENT_NOTHING;
  }
  if (client->sends > 0u) {
    if (!cycleiq_elapsed(client->sent_ms, now_ms, RESEND_MS)) {
      return CYCLEIQ_CFG_CLIENT_NOTHING;
    }
    if (client->sends == MAX_SENDS) {
      client->busy = false;
      *timed_out = client->request;
      return CYCLEIQ_CFG_CLIENT_TIMED_OUT;
    }
  }

  if (!cycleiq_build_config_request(frame, &client->request)) {
    return CYCLEIQ_CFG_CLIENT_NOTHING; /* can't happen: op and txn are valid */
  }
  client->sends++;
  client->sent_ms = now_ms;
  return CYCLEIQ_CFG_CLIENT_SEND;
}

cycleiq_cfg_client_rx_event_t
cycleiq_cfg_client_receive(cycleiq_cfg_client_t *client,
                           const cycleiq_frame_t *frame,
                           cycleiq_config_response_t *response) {
  /* The reader sets only the fields of the frame's op, so this adds them to
   * those of the frames before it. */
  cycleiq_config_response_t merged = client->answer;
  if (!cycleiq_read_config_response(frame, &merged)) {
    return CYCLEIQ_CFG_CLIENT_RX_NOTHING;
  }

  if (merged.txn == 0u) {
    if (merged.op != CYCLEIQ_CONFIG_RESPONSE_OP_WRITE ||
        merged.status != CYCLEIQ_CONFIG_STATUS_STORE_FAILED) {
      return CYCLEIQ_CFG_CLIENT_RX_NOTHING;
    }
    *response = merged;
    return CYCLEIQ_CFG_CLIENT_RX_STORE_FAILED;
  }

  const bool in_flight = client->busy && client->sends > 0u;
  const uint8_t needed_ops = answer_ops(client->request.op);
  if (!in_flight || merged.txn != client->request.txn ||
      merged.param_id != client->request.param_id ||
      (needed_ops & op_bit(merged.op)) == 0u) {
    return CYCLEIQ_CFG_CLIENT_RX_NOTHING;
  }

  client->answer = merged;
  client->received_ops |= op_bit(merged.op);
  if (merged.status == CYCLEIQ_CONFIG_STATUS_OK &&
      client->received_ops != needed_ops) {
    return CYCLEIQ_CFG_CLIENT_RX_NOTHING;
  }

  client->busy = false;
  *response = merged;
  if (client->request.op == CYCLEIQ_CONFIG_REQUEST_OP_DESCRIBE) {
    /* Not the op of whichever frame came last. */
    response->op = CYCLEIQ_CONFIG_RESPONSE_OP_DESC_META;
  }
  return CYCLEIQ_CFG_CLIENT_RX_ANSWERED;
}

/* ESC */

static bool same_request(const cycleiq_config_request_t *a,
                         const cycleiq_config_request_t *b) {
  return a->txn == b->txn && a->op == b->op && a->param_id == b->param_id &&
         a->value == b->value;
}

void cycleiq_cfg_server_init(cycleiq_cfg_server_t *server) {
  memset(server, 0, sizeof(*server));
}

cycleiq_cfg_server_event_t
cycleiq_cfg_server_accept(cycleiq_cfg_server_t *server,
                          const cycleiq_frame_t *frame,
                          cycleiq_config_request_t *request) {
  /* The reader leaves value as it is unless the op is WRITE. */
  cycleiq_config_request_t read = {.value = 0};
  if (!cycleiq_read_config_request(frame, &read)) {
    return CYCLEIQ_CFG_SERVER_NOT_A_REQUEST;
  }

  server->sent_count = 0u;
  if (same_request(&read, &server->request)) {
    return CYCLEIQ_CFG_SERVER_DUPLICATE;
  }
  server->request = read;
  server->answer_count = 0u;
  *request = read;
  return CYCLEIQ_CFG_SERVER_NEW;
}

bool cycleiq_cfg_server_answer(cycleiq_cfg_server_t *server,
                               const cycleiq_config_request_t *request,
                               const cycleiq_config_response_t *response) {
  const bool waiting = server->request.txn != 0u && server->answer_count == 0u;
  if (!waiting || !same_request(request, &server->request)) {
    return false;
  }

  const uint8_t ops = answer_ops(request->op);
  cycleiq_config_response_t part = *response;
  part.txn = request->txn;
  part.param_id = request->param_id;

  uint8_t count = 0u;
  for (unsigned op = CYCLEIQ_CONFIG_RESPONSE_OP_READ;
       op <= CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MAX; op++) {
    part.op = (cycleiq_config_response_op_t)op;
    if ((ops & op_bit(part.op)) == 0u) {
      continue;
    }
    /* If it is refused, the frames so far don't count: answer_count is still
     * 0. */
    if (!cycleiq_build_config_response(&server->answer[count], &part)) {
      return false;
    }
    count++;
    if (part.status != CYCLEIQ_CONFIG_STATUS_OK) {
      break;
    }
  }
  server->answer_count = count;
  return true;
}

bool cycleiq_cfg_server_poll(cycleiq_cfg_server_t *server,
                             cycleiq_frame_t *frame) {
  if (server->sent_count == server->answer_count) {
    return false;
  }
  *frame = server->answer[server->sent_count];
  server->sent_count++;
  return true;
}
