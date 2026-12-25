#include "cycleiq_protocol.h"

#include <stddef.h>
#include <string.h>

/* By path: gen/ is not on the consumers' include path. */
#include "../gen/cycleiq_dbc.h"

/* Every v1 frame has this length. */
#define CYCLEIQ_FRAME_LEN 8u

/* The generated pack and unpack functions check only the buffer's size. Range
 * checks below call the generated *_is_in_range() for each signal whose range
 * is narrower than its type; the others can't be out of range. */

static void cycleiq_frame_start(cycleiq_frame_t *frame, uint32_t id) {
  frame->id = id;
  frame->len = CYCLEIQ_FRAME_LEN;
}

static bool cycleiq_frame_is(const cycleiq_frame_t *frame, uint32_t id) {
  return frame != NULL && frame->id == id && frame->len == CYCLEIQ_FRAME_LEN;
}

bool cycleiq_frame_from_can(cycleiq_frame_t *frame, uint32_t id,
                            const uint8_t *data, uint8_t len) {
  if (frame == NULL || (data == NULL && len != 0u) ||
      len > CYCLEIQ_CAN_MAX_PAYLOAD_LEN) {
    return false;
  }

  frame->id = id;
  frame->len = len;
  memset(frame->data, 0, sizeof(frame->data));
  if (len != 0u) {
    memcpy(frame->data, data, len);
  }
  return true;
}

cycleiq_msg_t cycleiq_msg_of(uint32_t id) {
  switch (id) {
  case CYCLEIQ_ID_HEARTBEAT:
  case CYCLEIQ_ID_OFF:
  case CYCLEIQ_ID_COMMAND:
  case CYCLEIQ_ID_WALK:
  case CYCLEIQ_ID_STATE:
  case CYCLEIQ_ID_LIVE:
  case CYCLEIQ_ID_RIDER:
  case CYCLEIQ_ID_BATTERY:
  case CYCLEIQ_ID_THERMALS:
  case CYCLEIQ_ID_COUNTERS:
  case CYCLEIQ_ID_INFO:
  case CYCLEIQ_ID_CONFIG_REQUEST:
  case CYCLEIQ_ID_CONFIG_RESPONSE:
  case CYCLEIQ_ID_TUNING_LOG:
    return (cycleiq_msg_t)(id & 0xFFu);
  default:
    return CYCLEIQ_MSG_UNKNOWN;
  }
}

bool cycleiq_build_heartbeat(cycleiq_frame_t *frame,
                             const cycleiq_heartbeat_t *heartbeat) {
  if (frame == NULL || heartbeat == NULL) {
    return false;
  }

  const struct cycleiq_dbc_heartbeat_t raw = {
      .proto_major = heartbeat->proto_major,
      .proto_minor = heartbeat->proto_minor,
      .seq = heartbeat->seq,
      .esc_boot_id = heartbeat->esc_boot_id,
  };
  cycleiq_frame_start(frame, CYCLEIQ_ID_HEARTBEAT);
  return cycleiq_dbc_heartbeat_pack(frame->data, &raw, sizeof(frame->data)) > 0;
}

bool cycleiq_read_heartbeat(const cycleiq_frame_t *frame,
                            cycleiq_heartbeat_t *heartbeat) {
  struct cycleiq_dbc_heartbeat_t raw;
  if (heartbeat == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_HEARTBEAT) ||
      cycleiq_dbc_heartbeat_unpack(&raw, frame->data, frame->len) != 0) {
    return false;
  }

  heartbeat->proto_major = raw.proto_major;
  heartbeat->proto_minor = raw.proto_minor;
  heartbeat->seq = raw.seq;
  heartbeat->esc_boot_id = raw.esc_boot_id;
  return true;
}

bool cycleiq_build_off(cycleiq_frame_t *frame, const cycleiq_off_t *off) {
  if (frame == NULL || off == NULL) {
    return false;
  }

  const struct cycleiq_dbc_off_t raw = {.reason = off->reason};
  cycleiq_frame_start(frame, CYCLEIQ_ID_OFF);
  return cycleiq_dbc_off_pack(frame->data, &raw, sizeof(frame->data)) > 0;
}

bool cycleiq_read_off(const cycleiq_frame_t *frame, cycleiq_off_t *off) {
  struct cycleiq_dbc_off_t raw;
  if (off == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_OFF) ||
      cycleiq_dbc_off_unpack(&raw, frame->data, frame->len) != 0) {
    return false;
  }

  off->reason = raw.reason;
  return true;
}

bool cycleiq_build_command(cycleiq_frame_t *frame,
                           const cycleiq_command_t *command) {
  if (frame == NULL || command == NULL ||
      !cycleiq_dbc_command_seq_is_in_range(command->seq)) {
    return false;
  }

  const struct cycleiq_dbc_command_t raw = {
      .seq = command->seq,
      .cmd = command->cmd,
      .arg = command->arg,
  };
  cycleiq_frame_start(frame, CYCLEIQ_ID_COMMAND);
  return cycleiq_dbc_command_pack(frame->data, &raw, sizeof(frame->data)) > 0;
}

bool cycleiq_read_command(const cycleiq_frame_t *frame,
                          cycleiq_command_t *command) {
  struct cycleiq_dbc_command_t raw;
  if (command == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_COMMAND) ||
      cycleiq_dbc_command_unpack(&raw, frame->data, frame->len) != 0 ||
      !cycleiq_dbc_command_seq_is_in_range(raw.seq)) {
    return false;
  }

  command->seq = raw.seq;
  command->cmd = raw.cmd;
  command->arg = raw.arg;
  return true;
}

bool cycleiq_build_walk(cycleiq_frame_t *frame, const cycleiq_walk_t *walk) {
  if (frame == NULL || walk == NULL) {
    return false;
  }

  const struct cycleiq_dbc_walk_t raw = {.counter = walk->counter};
  cycleiq_frame_start(frame, CYCLEIQ_ID_WALK);
  return cycleiq_dbc_walk_pack(frame->data, &raw, sizeof(frame->data)) > 0;
}

bool cycleiq_read_walk(const cycleiq_frame_t *frame, cycleiq_walk_t *walk) {
  struct cycleiq_dbc_walk_t raw;
  if (walk == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_WALK) ||
      cycleiq_dbc_walk_unpack(&raw, frame->data, frame->len) != 0) {
    return false;
  }

  walk->counter = raw.counter;
  return true;
}
