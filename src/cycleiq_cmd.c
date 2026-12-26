#include "cycleiq_link.h"

#include <stddef.h>
#include <string.h>

/* By path: gen/ is not on the consumers' include path. */
#include "../gen/cycleiq_dbc.h"
#include "cycleiq_time.h"

#define RESEND_MS 100u
#define MAX_SENDS 6u /* the first one and 5 resends */

/* Display */

/* Never 0, and never the number the ESC received last: it would take the
 * command for a resend. That can only come up after the display restarted. */
static uint8_t next_seq(const cycleiq_cmd_tx_t *tx) {
  uint8_t seq = tx->last_seq;
  do {
    seq = seq == UINT8_MAX ? 1u : (uint8_t)(seq + 1u);
  } while (seq == tx->esc_seq);
  return seq;
}

static void finish_first(cycleiq_cmd_tx_t *tx, cycleiq_command_t *finished) {
  *finished = tx->commands[0];
  tx->count--;
  memmove(&tx->commands[0], &tx->commands[1],
          tx->count * sizeof(tx->commands[0]));
  tx->sends = 0u;
}

void cycleiq_cmd_tx_init(cycleiq_cmd_tx_t *tx) { memset(tx, 0, sizeof(*tx)); }

void cycleiq_cmd_tx_reset(cycleiq_cmd_tx_t *tx) {
  /* The numbering goes on: the ESC may still remember the last number. */
  tx->count = 0u;
  tx->sends = 0u;
}

bool cycleiq_cmd_tx_submit(cycleiq_cmd_tx_t *tx, uint8_t cmd, uint8_t arg) {
  if (tx->count == CYCLEIQ_CMD_TX_CAPACITY) {
    return false;
  }
  tx->commands[tx->count] = (cycleiq_command_t){.cmd = cmd, .arg = arg};
  tx->count++;
  return true;
}

cycleiq_cmd_tx_event_t cycleiq_cmd_tx_poll(cycleiq_cmd_tx_t *tx,
                                           uint32_t now_ms,
                                           cycleiq_frame_t *frame,
                                           cycleiq_command_t *timed_out) {
  if (tx->count == 0u) {
    return CYCLEIQ_CMD_TX_NOTHING;
  }

  if (tx->sends == 0u) {
    tx->last_seq = next_seq(tx);
    tx->commands[0].seq = tx->last_seq;
  } else if (!cycleiq_elapsed(tx->sent_ms, now_ms, RESEND_MS)) {
    return CYCLEIQ_CMD_TX_NOTHING;
  } else if (tx->sends == MAX_SENDS) {
    finish_first(tx, timed_out);
    return CYCLEIQ_CMD_TX_TIMED_OUT;
  }

  if (!cycleiq_build_command(frame, &tx->commands[0])) {
    return CYCLEIQ_CMD_TX_NOTHING; /* can't happen: the number is never 0 */
  }
  tx->sends++;
  tx->sent_ms = now_ms;
  return CYCLEIQ_CMD_TX_SEND;
}

bool cycleiq_cmd_tx_receive(cycleiq_cmd_tx_t *tx, const cycleiq_frame_t *frame,
                            cycleiq_command_t *answered, uint8_t *result) {
  cycleiq_state_t state;
  if (!cycleiq_read_state(frame, &state)) {
    return false;
  }

  tx->esc_seq = state.cmd_seq;
  const bool in_flight = tx->sends > 0u;
  if (!in_flight || state.cmd_seq != tx->commands[0].seq) {
    return false;
  }
  finish_first(tx, answered);
  *result = state.cmd_result;
  return true;
}

/* ESC */

void cycleiq_cmd_rx_init(cycleiq_cmd_rx_t *rx) { memset(rx, 0, sizeof(*rx)); }

cycleiq_cmd_rx_event_t cycleiq_cmd_rx_accept(cycleiq_cmd_rx_t *rx,
                                             const cycleiq_frame_t *frame,
                                             cycleiq_command_t *command) {
  cycleiq_command_t read;
  if (!cycleiq_read_command(frame, &read)) {
    return CYCLEIQ_CMD_RX_NOT_A_COMMAND;
  }
  if (read.seq == rx->received_seq) {
    return CYCLEIQ_CMD_RX_DUPLICATE;
  }
  rx->received_seq = read.seq;
  *command = read;
  return CYCLEIQ_CMD_RX_NEW;
}

bool cycleiq_cmd_rx_report(cycleiq_cmd_rx_t *rx, uint8_t result) {
  if (rx->answered_seq == rx->received_seq ||
      result == CYCLEIQ_COMMAND_RESULT_NONE ||
      !cycleiq_dbc_state_cmd_result_is_in_range(result)) {
    return false;
  }
  rx->answered_seq = rx->received_seq;
  rx->result = result;
  return true;
}

void cycleiq_cmd_rx_answer(const cycleiq_cmd_rx_t *rx, cycleiq_state_t *state) {
  state->cmd_seq = rx->answered_seq;
  state->cmd_result = rx->result;
}
