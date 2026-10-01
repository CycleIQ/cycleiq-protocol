#include "cycleiq_protocol.h"

#include <stddef.h>
#include <string.h>

static void cycleiq_write_u16(uint8_t *out, uint16_t value) {
  out[0] = (uint8_t)(value >> 8);
  out[1] = (uint8_t)value;
}

static uint16_t cycleiq_read_u16(const uint8_t *in) {
  return ((uint16_t)in[0] << 8) | in[1];
}

static bool cycleiq_valid_support_mode(cycleiq_support_mode_t mode) {
  return mode == CYCLEIQ_SUPPORT_MODE_PAS ||
         mode == CYCLEIQ_SUPPORT_MODE_TORQUE;
}

static bool cycleiq_valid_ride_mode(cycleiq_ride_mode_t mode) {
  return mode == CYCLEIQ_RIDE_MODE_NORMAL ||
         mode == CYCLEIQ_RIDE_MODE_MOUNTAIN;
}

static bool cycleiq_set_len(cycleiq_frame_t *frame, uint8_t len) {
  if (frame == NULL || len > CYCLEIQ_CAN_MAX_PAYLOAD_LEN) {
    return false;
  }

  frame->len = len;
  return true;
}

static bool cycleiq_is_command(const cycleiq_frame_t *frame,
                                cycleiq_command_t command, uint8_t len) {
  return frame != NULL &&
         cycleiq_frame_is_for_node(frame, CYCLEIQ_ESC_CAN_ID) &&
         cycleiq_frame_type(frame) == command && frame->len == len;
}

static bool cycleiq_is_telemetry(const cycleiq_frame_t *frame,
                                  cycleiq_telemetry_t telemetry, uint8_t len) {
  return frame != NULL &&
         cycleiq_frame_is_for_node(frame, CYCLEIQ_DISPLAY_CAN_ID) &&
         cycleiq_frame_type(frame) == telemetry && frame->len == len;
}

void cycleiq_frame_init(cycleiq_frame_t *frame, uint8_t destination_node_id,
                        uint8_t type) {
  if (frame == NULL) {
    return;
  }

  frame->id = CYCLEIQ_CAN_FRAME_ID(destination_node_id, type);
  frame->len = 0;
  memset(frame->data, 0, sizeof(frame->data));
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

bool cycleiq_frame_is_for_node(const cycleiq_frame_t *frame, uint8_t node_id) {
  return frame != NULL && CYCLEIQ_CAN_NODE_ID(frame->id) == node_id;
}

uint8_t cycleiq_frame_type(const cycleiq_frame_t *frame) {
  return frame == NULL ? 0u : (uint8_t)CYCLEIQ_CAN_PACKET_TYPE(frame->id);
}

bool cycleiq_gear_up(cycleiq_frame_t *frame) {
  cycleiq_frame_init(frame, CYCLEIQ_ESC_CAN_ID, CYCLEIQ_COMMAND_GEAR_UP);
  return cycleiq_set_len(frame, CYCLEIQ_COMMAND_EMPTY_LEN);
}

bool cycleiq_gear_down(cycleiq_frame_t *frame) {
  cycleiq_frame_init(frame, CYCLEIQ_ESC_CAN_ID, CYCLEIQ_COMMAND_GEAR_DOWN);
  return cycleiq_set_len(frame, CYCLEIQ_COMMAND_EMPTY_LEN);
}

bool cycleiq_set_support_mode(cycleiq_frame_t *frame,
                              cycleiq_support_mode_t mode) {
  if (!cycleiq_valid_support_mode(mode)) {
    return false;
  }

  cycleiq_frame_init(frame, CYCLEIQ_ESC_CAN_ID,
                      CYCLEIQ_COMMAND_SET_SUPPORT_MODE);
  if (!cycleiq_set_len(frame, CYCLEIQ_COMMAND_SUPPORT_MODE_LEN)) {
    return false;
  }
  frame->data[0] = (uint8_t)mode;
  return true;
}

bool cycleiq_set_ride_mode(cycleiq_frame_t *frame, cycleiq_ride_mode_t mode) {
  if (!cycleiq_valid_ride_mode(mode)) {
    return false;
  }

  cycleiq_frame_init(frame, CYCLEIQ_ESC_CAN_ID,
                      CYCLEIQ_COMMAND_SET_RIDE_MODE);
  if (!cycleiq_set_len(frame, CYCLEIQ_COMMAND_RIDE_MODE_LEN)) {
    return false;
  }
  frame->data[0] = (uint8_t)mode;
  return true;
}

bool cycleiq_set_walk(cycleiq_frame_t *frame, bool enabled) {
  cycleiq_frame_init(frame, CYCLEIQ_ESC_CAN_ID, CYCLEIQ_COMMAND_SET_WALK);
  if (!cycleiq_set_len(frame, CYCLEIQ_COMMAND_WALK_LEN)) {
    return false;
  }
  frame->data[0] = enabled ? 1u : 0u;
  return true;
}

bool cycleiq_sync_request(cycleiq_frame_t *frame) {
  cycleiq_frame_init(frame, CYCLEIQ_ESC_CAN_ID,
                      CYCLEIQ_COMMAND_SYNC_REQUEST);
  return cycleiq_set_len(frame, CYCLEIQ_COMMAND_EMPTY_LEN);
}

bool cycleiq_set_controller_enabled(cycleiq_frame_t *frame, bool enabled) {
  cycleiq_frame_init(frame, CYCLEIQ_ESC_CAN_ID,
                      CYCLEIQ_COMMAND_SET_CONTROLLER_ENABLED);
  if (!cycleiq_set_len(frame, CYCLEIQ_COMMAND_CONTROLLER_ENABLED_LEN)) {
    return false;
  }
  frame->data[0] = enabled ? 1u : 0u;
  return true;
}

bool cycleiq_read_command_support_mode(const cycleiq_frame_t *frame,
                                       cycleiq_support_mode_t *mode) {
  if (mode == NULL || !cycleiq_is_command(frame,
                                           CYCLEIQ_COMMAND_SET_SUPPORT_MODE,
                                           CYCLEIQ_COMMAND_SUPPORT_MODE_LEN)) {
    return false;
  }
  *mode = (cycleiq_support_mode_t)frame->data[0];
  return cycleiq_valid_support_mode(*mode);
}

bool cycleiq_read_command_ride_mode(const cycleiq_frame_t *frame,
                                    cycleiq_ride_mode_t *mode) {
  if (mode == NULL || !cycleiq_is_command(frame,
                                           CYCLEIQ_COMMAND_SET_RIDE_MODE,
                                           CYCLEIQ_COMMAND_RIDE_MODE_LEN)) {
    return false;
  }
  *mode = (cycleiq_ride_mode_t)frame->data[0];
  return cycleiq_valid_ride_mode(*mode);
}

bool cycleiq_read_command_walk(const cycleiq_frame_t *frame, bool *enabled) {
  if (enabled == NULL ||
      !cycleiq_is_command(frame, CYCLEIQ_COMMAND_SET_WALK,
                           CYCLEIQ_COMMAND_WALK_LEN) ||
      frame->data[0] > 1u) {
    return false;
  }
  *enabled = frame->data[0] != 0u;
  return true;
}

bool cycleiq_read_command_controller_enabled(const cycleiq_frame_t *frame,
                                             bool *enabled) {
  if (enabled == NULL ||
      !cycleiq_is_command(frame, CYCLEIQ_COMMAND_SET_CONTROLLER_ENABLED,
                           CYCLEIQ_COMMAND_CONTROLLER_ENABLED_LEN) ||
      frame->data[0] > 1u) {
    return false;
  }
  *enabled = frame->data[0] != 0u;
  return true;
}

bool cycleiq_telemetry_state(cycleiq_frame_t *frame, uint8_t gear,
                             cycleiq_support_mode_t support_mode,
                             cycleiq_ride_mode_t ride_mode, bool walk_active,
                             bool controller_enabled) {
  if (!cycleiq_valid_support_mode(support_mode) ||
      !cycleiq_valid_ride_mode(ride_mode)) {
    return false;
  }

  cycleiq_frame_init(frame, CYCLEIQ_DISPLAY_CAN_ID, CYCLEIQ_TELEMETRY_STATE);
  if (!cycleiq_set_len(frame, CYCLEIQ_TELEMETRY_STATE_LEN)) {
    return false;
  }
  frame->data[0] = gear;
  frame->data[1] = (uint8_t)support_mode;
  frame->data[2] = (uint8_t)ride_mode;
  frame->data[3] = walk_active ? 1u : 0u;
  frame->data[4] = controller_enabled ? 1u : 0u;
  return true;
}

bool cycleiq_telemetry_live(cycleiq_frame_t *frame, uint16_t speed_ckph,
                            int16_t power_w) {
  cycleiq_frame_init(frame, CYCLEIQ_DISPLAY_CAN_ID, CYCLEIQ_TELEMETRY_LIVE);
  if (!cycleiq_set_len(frame, CYCLEIQ_TELEMETRY_LIVE_LEN)) {
    return false;
  }
  cycleiq_write_u16(&frame->data[0], speed_ckph);
  cycleiq_write_u16(&frame->data[2], (uint16_t)power_w);
  return true;
}

bool cycleiq_telemetry_thermals(cycleiq_frame_t *frame, int8_t motor_c,
                                int8_t controller_c) {
  cycleiq_frame_init(frame, CYCLEIQ_DISPLAY_CAN_ID,
                      CYCLEIQ_TELEMETRY_THERMALS);
  if (!cycleiq_set_len(frame, CYCLEIQ_TELEMETRY_THERMALS_LEN)) {
    return false;
  }
  frame->data[0] = (uint8_t)motor_c;
  frame->data[1] = (uint8_t)controller_c;
  return true;
}

bool cycleiq_telemetry_battery(cycleiq_frame_t *frame, uint8_t percentage,
                               uint16_t voltage_cv) {
  if (percentage > 100u) {
    return false;
  }

  cycleiq_frame_init(frame, CYCLEIQ_DISPLAY_CAN_ID,
                      CYCLEIQ_TELEMETRY_BATTERY);
  if (!cycleiq_set_len(frame, CYCLEIQ_TELEMETRY_BATTERY_LEN)) {
    return false;
  }
  frame->data[0] = percentage;
  cycleiq_write_u16(&frame->data[1], voltage_cv);
  return true;
}

bool cycleiq_read_state(const cycleiq_frame_t *frame, uint8_t *gear,
                        cycleiq_support_mode_t *support_mode,
                        cycleiq_ride_mode_t *ride_mode, bool *walk_active,
                        bool *controller_enabled) {
  if (gear == NULL || support_mode == NULL || ride_mode == NULL ||
      walk_active == NULL || controller_enabled == NULL ||
      !cycleiq_is_telemetry(frame, CYCLEIQ_TELEMETRY_STATE,
                             CYCLEIQ_TELEMETRY_STATE_LEN) ||
      frame->data[3] > 1u || frame->data[4] > 1u) {
    return false;
  }
  *support_mode = (cycleiq_support_mode_t)frame->data[1];
  *ride_mode = (cycleiq_ride_mode_t)frame->data[2];
  if (!cycleiq_valid_support_mode(*support_mode) ||
      !cycleiq_valid_ride_mode(*ride_mode)) {
    return false;
  }
  *gear = frame->data[0];
  *walk_active = frame->data[3] != 0u;
  *controller_enabled = frame->data[4] != 0u;
  return true;
}

bool cycleiq_read_live(const cycleiq_frame_t *frame, uint16_t *speed_ckph,
                       int16_t *power_w) {
  if (speed_ckph == NULL || power_w == NULL ||
      !cycleiq_is_telemetry(frame, CYCLEIQ_TELEMETRY_LIVE,
                             CYCLEIQ_TELEMETRY_LIVE_LEN)) {
    return false;
  }
  *speed_ckph = cycleiq_read_u16(&frame->data[0]);
  *power_w = (int16_t)cycleiq_read_u16(&frame->data[2]);
  return true;
}

bool cycleiq_read_thermals(const cycleiq_frame_t *frame, int8_t *motor_c,
                           int8_t *controller_c) {
  if (motor_c == NULL || controller_c == NULL ||
      !cycleiq_is_telemetry(frame, CYCLEIQ_TELEMETRY_THERMALS,
                             CYCLEIQ_TELEMETRY_THERMALS_LEN)) {
    return false;
  }
  *motor_c = (int8_t)frame->data[0];
  *controller_c = (int8_t)frame->data[1];
  return true;
}

bool cycleiq_read_battery(const cycleiq_frame_t *frame, uint8_t *percentage,
                          uint16_t *voltage_cv) {
  if (percentage == NULL || voltage_cv == NULL ||
      !cycleiq_is_telemetry(frame, CYCLEIQ_TELEMETRY_BATTERY,
                             CYCLEIQ_TELEMETRY_BATTERY_LEN) ||
      frame->data[0] > 100u) {
    return false;
  }
  *percentage = frame->data[0];
  *voltage_cv = cycleiq_read_u16(&frame->data[1]);
  return true;
}
