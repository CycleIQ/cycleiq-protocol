#ifndef CYCLEIQ_LINK_H
#define CYCLEIQ_LINK_H

/* CycleIQ protocol v1: the behaviour both sides must agree on
 * (docs/spec.md).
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

/* Display: ride commands, one at a time, resent until the ESC answers. */

/* One in flight and a queue of 4. */
#define CYCLEIQ_CMD_TX_CAPACITY 5u

typedef struct {
  cycleiq_command_t commands[CYCLEIQ_CMD_TX_CAPACITY]; /* oldest first */
  uint8_t count;
  uint8_t sends; /* of commands[0]; 0 = not in flight yet, not numbered */
  uint32_t sent_ms;
  uint8_t last_seq; /* the last number given out */
  uint8_t esc_seq;  /* the last command's number, as the ESC reports it */
} cycleiq_cmd_tx_t;

typedef enum {
  CYCLEIQ_CMD_TX_NOTHING,
  CYCLEIQ_CMD_TX_SEND,
  CYCLEIQ_CMD_TX_TIMED_OUT,
} cycleiq_cmd_tx_event_t;

/* At power-on. */
void cycleiq_cmd_tx_init(cycleiq_cmd_tx_t *tx);

/* When the ESC is lost: drops the command in flight and the queue, without
 * reporting them. */
void cycleiq_cmd_tx_reset(cycleiq_cmd_tx_t *tx);

/* Adds a CYCLEIQ_COMMAND_*; arg is 0 for commands without an argument. False if
 * the queue is full: the command is not sent. */
bool cycleiq_cmd_tx_submit(cycleiq_cmd_tx_t *tx, uint8_t cmd, uint8_t arg);

/* Call it every few milliseconds.
 * SEND: send *frame now, a new command or a resend.
 * TIMED_OUT: *timed_out was sent and then resent 5 times without an answer, and
 * is dropped. The next command goes out with the next call.
 * Only that event's output is written. */
cycleiq_cmd_tx_event_t cycleiq_cmd_tx_poll(cycleiq_cmd_tx_t *tx,
                                           uint32_t now_ms,
                                           cycleiq_frame_t *frame,
                                           cycleiq_command_t *timed_out);

/* Hand in every received frame. True if it is a state frame that answers the
 * command in flight: *answered is that command and *result its
 * CYCLEIQ_COMMAND_RESULT_*. Otherwise neither is written. */
bool cycleiq_cmd_tx_receive(cycleiq_cmd_tx_t *tx, const cycleiq_frame_t *frame,
                            cycleiq_command_t *answered, uint8_t *result);

/* ESC: applies each ride command once, and answers it. */

typedef struct {
  uint8_t received_seq; /* 0 = none since BOOT */
  uint8_t answered_seq; /* the last one with a result; 0 = none */
  uint8_t result;       /* of answered_seq */
} cycleiq_cmd_rx_t;

typedef enum {
  CYCLEIQ_CMD_RX_NOT_A_COMMAND,
  CYCLEIQ_CMD_RX_NEW,
  CYCLEIQ_CMD_RX_DUPLICATE,
} cycleiq_cmd_rx_event_t;

/* At every BOOT: no command yet. */
void cycleiq_cmd_rx_init(cycleiq_cmd_rx_t *rx);

/* Hand in every received frame.
 * NEW: apply or reject *command, then call cycleiq_cmd_rx_report().
 * DUPLICATE: a resend; don't apply it. *command is not written.
 * After both, send a state frame in the next tick. */
cycleiq_cmd_rx_event_t cycleiq_cmd_rx_accept(cycleiq_cmd_rx_t *rx,
                                             const cycleiq_frame_t *frame,
                                             cycleiq_command_t *command);

/* The new command's CYCLEIQ_COMMAND_RESULT_*. False, and nothing changes, if no
 * command is waiting for one, or if it is NONE or above 15. */
bool cycleiq_cmd_rx_report(cycleiq_cmd_rx_t *rx, uint8_t result);

/* Sets cmd_seq and cmd_result, for every state frame. A new command shows up
 * only once its result is reported, so the display never sees one without the
 * other. */
void cycleiq_cmd_rx_answer(const cycleiq_cmd_rx_t *rx, cycleiq_state_t *state);

/* Display: reads, writes and describes rider parameters, one transaction at a
 * time, resent until the ESC's answer is complete. */

typedef struct {
  bool busy; /* from the request to its answer or timeout */
  cycleiq_config_request_t request;
  uint8_t sends; /* of request; 0 = not sent yet */
  uint32_t sent_ms;
  uint8_t received_ops;             /* bit n: response op n */
  cycleiq_config_response_t answer; /* merged from received_ops */
} cycleiq_cfg_client_t;

typedef enum {
  CYCLEIQ_CFG_CLIENT_NOTHING,
  CYCLEIQ_CFG_CLIENT_SEND,
  CYCLEIQ_CFG_CLIENT_TIMED_OUT,
} cycleiq_cfg_client_event_t;

typedef enum {
  CYCLEIQ_CFG_CLIENT_RX_NOTHING,
  CYCLEIQ_CFG_CLIENT_RX_ANSWERED,
  CYCLEIQ_CFG_CLIENT_RX_STORE_FAILED,
} cycleiq_cfg_client_rx_event_t;

/* At power-on. */
void cycleiq_cfg_client_init(cycleiq_cfg_client_t *client);

/* When the ESC is lost: drops the transaction in flight without reporting it.
 */
void cycleiq_cfg_client_reset(cycleiq_cfg_client_t *client);

/* Start a transaction; the next poll sends it. False, and nothing changes, if
 * one is still in flight. */
bool cycleiq_cfg_client_read(cycleiq_cfg_client_t *client, uint16_t param_id);
bool cycleiq_cfg_client_write(cycleiq_cfg_client_t *client, uint16_t param_id,
                              int32_t value);
bool cycleiq_cfg_client_describe(cycleiq_cfg_client_t *client,
                                 uint16_t param_id);

/* Call it every few milliseconds.
 * SEND: send *frame now, a new request or a resend.
 * TIMED_OUT: *timed_out was sent and then resent 3 times without a full answer,
 * and is dropped. A write may still have been applied.
 * Only that event's output is written. */
cycleiq_cfg_client_event_t
cycleiq_cfg_client_poll(cycleiq_cfg_client_t *client, uint32_t now_ms,
                        cycleiq_frame_t *frame,
                        cycleiq_config_request_t *timed_out);

/* Hand in every received frame. *response is written only with an event.
 * ANSWERED: the transaction in flight is over. Check the status first. The
 * answer to a describe has the op DESC_META and, if its status is OK, min and
 * max as well.
 * STORE_FAILED: the ESC couldn't save an earlier write of response->param_id
 * that it had answered with OK. The transaction in flight goes on. */
cycleiq_cfg_client_rx_event_t
cycleiq_cfg_client_receive(cycleiq_cfg_client_t *client,
                           const cycleiq_frame_t *frame,
                           cycleiq_config_response_t *response);

/* ESC: handles each config request once, and repeats its answer if the display
 * asks again. */

/* The answer to a describe: DESC_META, DESC_MIN and DESC_MAX. */
#define CYCLEIQ_CFG_ANSWER_FRAMES 3u

typedef struct {
  cycleiq_config_request_t request; /* the last one; txn 0 = none since BOOT */
  cycleiq_frame_t answer[CYCLEIQ_CFG_ANSWER_FRAMES];
  uint8_t answer_count; /* 0 = request isn't answered yet */
  uint8_t sent_count;   /* of answer */
} cycleiq_cfg_server_t;

typedef enum {
  CYCLEIQ_CFG_SERVER_NOT_A_REQUEST,
  CYCLEIQ_CFG_SERVER_NEW,
  CYCLEIQ_CFG_SERVER_DUPLICATE,
} cycleiq_cfg_server_event_t;

/* At every BOOT: no request yet. */
void cycleiq_cfg_server_init(cycleiq_cfg_server_t *server);

/* Hand in every frame received while the display's heartbeat is alive.
 * NEW: read, write or describe as *request says, then call
 * cycleiq_cfg_server_answer(). What was left to send of the previous answer is
 * dropped.
 * DUPLICATE: a resend; don't apply it. cycleiq_cfg_server_poll() gives out the
 * same answer again. *request is not written. */
cycleiq_cfg_server_event_t
cycleiq_cfg_server_accept(cycleiq_cfg_server_t *server,
                          const cycleiq_frame_t *frame,
                          cycleiq_config_request_t *request);

/* The answer to *request, as cycleiq_cfg_server_accept() gave it out: the
 * status and the read_value, the write_value or the whole description. Its op,
 * txn and param_id are ignored: they come from the request.
 * False, and nothing changes, if *request is already answered or no longer the
 * last one, or if the description is out of range.
 * A STORE_FAILED that comes later is no answer: send it with
 * cycleiq_build_config_response(), as a WRITE with txn 0. */
bool cycleiq_cfg_server_answer(cycleiq_cfg_server_t *server,
                               const cycleiq_config_request_t *request,
                               const cycleiq_config_response_t *response);

/* True if there is a frame to send: *frame, the next one of the answer. Call it
 * as often as the ESC has room for a frame. */
bool cycleiq_cfg_server_poll(cycleiq_cfg_server_t *server,
                             cycleiq_frame_t *frame);

#ifdef __cplusplus
}
#endif

#endif
