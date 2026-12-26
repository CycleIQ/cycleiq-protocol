#include "cycleiq_protocol.h"

#include <stddef.h>
#include <string.h>

/* By path: gen/ is not on the consumers' include path. */
#include "../gen/cycleiq_dbc.h"

/* Every v1 frame has this length. */
#define CYCLEIQ_FRAME_LEN 8u

/* The generated pack and unpack functions check only the buffer's size. Range
 * checks below call the generated *_is_in_range() for each signal whose range
 * is narrower than its type; the others can't be out of range. A builder
 * refuses an NA value given as a valid one. Those range checks cover it, except
 * in the tuning log, whose ranges include the NA values. */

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

bool cycleiq_build_config_request(cycleiq_frame_t *frame,
                                  const cycleiq_config_request_t *request) {
  if (frame == NULL || request == NULL ||
      !cycleiq_dbc_config_request_txn_is_in_range(request->txn)) {
    return false;
  }

  struct cycleiq_dbc_config_request_t raw = {
      .txn = request->txn,
      .param_id = request->param_id,
  };
  switch (request->op) {
  case CYCLEIQ_CONFIG_REQUEST_OP_READ:
  case CYCLEIQ_CONFIG_REQUEST_OP_DESCRIBE:
    break;
  case CYCLEIQ_CONFIG_REQUEST_OP_WRITE:
    raw.value = request->value;
    break;
  default:
    return false;
  }
  raw.op = (uint8_t)request->op;
  cycleiq_frame_start(frame, CYCLEIQ_ID_CONFIG_REQUEST);
  return cycleiq_dbc_config_request_pack(frame->data, &raw,
                                         sizeof(frame->data)) > 0;
}

bool cycleiq_read_config_request(const cycleiq_frame_t *frame,
                                 cycleiq_config_request_t *request) {
  struct cycleiq_dbc_config_request_t raw;
  if (request == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_CONFIG_REQUEST) ||
      cycleiq_dbc_config_request_unpack(&raw, frame->data, frame->len) != 0 ||
      !cycleiq_dbc_config_request_txn_is_in_range(raw.txn)) {
    return false;
  }

  switch (raw.op) {
  case CYCLEIQ_CONFIG_REQUEST_OP_READ:
  case CYCLEIQ_CONFIG_REQUEST_OP_DESCRIBE:
    break;
  case CYCLEIQ_CONFIG_REQUEST_OP_WRITE:
    request->value = raw.value;
    break;
  default:
    return false;
  }
  request->op = (cycleiq_config_request_op_t)raw.op;
  request->txn = raw.txn;
  request->param_id = raw.param_id;
  return true;
}

bool cycleiq_build_state(cycleiq_frame_t *frame, const cycleiq_state_t *state) {
  /* The C enums are compared at full width: narrowed to the generated
   * functions' uint8_t, 256 would pass as 0. */
  if (frame == NULL || state == NULL ||
      !cycleiq_dbc_state_gear_is_in_range(state->gear) ||
      !cycleiq_dbc_state_mode_is_in_range(state->mode) ||
      (unsigned)state->ride_mode > CYCLEIQ_RIDE_MODE_MOUNTAIN ||
      (unsigned)state->power_state > CYCLEIQ_POWER_STATE_FAULT ||
      !cycleiq_dbc_state_cmd_result_is_in_range(state->cmd_result)) {
    return false;
  }

  const struct cycleiq_dbc_state_t raw = {
      .gear = state->gear,
      .mode = state->mode,
      .ride_mode = (uint8_t)state->ride_mode,
      .walk_active = state->walk_active,
      .brake = state->brake,
      .throttle = state->throttle,
      .power_state = (uint8_t)state->power_state,
      .limit_reason = state->limit_reason,
      .faults = state->faults,
      .vesc_fault = state->vesc_fault,
      .cmd_seq = state->cmd_seq,
      .cmd_result = state->cmd_result,
  };
  cycleiq_frame_start(frame, CYCLEIQ_ID_STATE);
  return cycleiq_dbc_state_pack(frame->data, &raw, sizeof(frame->data)) > 0;
}

bool cycleiq_read_state(const cycleiq_frame_t *frame, cycleiq_state_t *state) {
  struct cycleiq_dbc_state_t raw;
  if (state == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_STATE) ||
      cycleiq_dbc_state_unpack(&raw, frame->data, frame->len) != 0 ||
      !cycleiq_dbc_state_ride_mode_is_in_range(raw.ride_mode) ||
      !cycleiq_dbc_state_power_state_is_in_range(raw.power_state)) {
    return false;
  }

  state->gear = raw.gear;
  state->mode = raw.mode;
  state->ride_mode = (cycleiq_ride_mode_t)raw.ride_mode;
  state->walk_active = raw.walk_active != 0u;
  state->brake = raw.brake != 0u;
  state->throttle = raw.throttle != 0u;
  state->power_state = (cycleiq_power_state_t)raw.power_state;
  state->limit_reason = raw.limit_reason;
  state->faults = raw.faults;
  state->vesc_fault = raw.vesc_fault;
  state->cmd_seq = raw.cmd_seq;
  state->cmd_result = raw.cmd_result;
  return true;
}

bool cycleiq_build_live(cycleiq_frame_t *frame, const cycleiq_live_t *live) {
  if (frame == NULL || live == NULL ||
      (live->speed_ckph_valid &&
       !cycleiq_dbc_live_speed_ckph_is_in_range(live->speed_ckph))) {
    return false;
  }

  const struct cycleiq_dbc_live_t raw = {
      .speed_ckph = live->speed_ckph_valid
                        ? live->speed_ckph
                        : CYCLEIQ_DBC_LIVE_SPEED_CKPH_NA_CHOICE,
      .power_w = live->power_w,
      .battery_current_da = live->battery_current_da,
      .motor_current_da = live->motor_current_da,
  };
  cycleiq_frame_start(frame, CYCLEIQ_ID_LIVE);
  return cycleiq_dbc_live_pack(frame->data, &raw, sizeof(frame->data)) > 0;
}

bool cycleiq_read_live(const cycleiq_frame_t *frame, cycleiq_live_t *live) {
  struct cycleiq_dbc_live_t raw;
  if (live == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_LIVE) ||
      cycleiq_dbc_live_unpack(&raw, frame->data, frame->len) != 0) {
    return false;
  }

  const bool speed_valid =
      raw.speed_ckph != CYCLEIQ_DBC_LIVE_SPEED_CKPH_NA_CHOICE;
  if (speed_valid && !cycleiq_dbc_live_speed_ckph_is_in_range(raw.speed_ckph)) {
    return false;
  }

  live->speed_ckph_valid = speed_valid;
  live->speed_ckph = speed_valid ? raw.speed_ckph : 0u;
  live->power_w = raw.power_w;
  live->battery_current_da = raw.battery_current_da;
  live->motor_current_da = raw.motor_current_da;
  return true;
}

bool cycleiq_build_rider(cycleiq_frame_t *frame, const cycleiq_rider_t *rider) {
  if (frame == NULL || rider == NULL ||
      (rider->cadence_rpm_valid &&
       !cycleiq_dbc_rider_cadence_rpm_is_in_range(rider->cadence_rpm)) ||
      (rider->torque_dnm_valid &&
       !cycleiq_dbc_rider_torque_dnm_is_in_range(rider->torque_dnm)) ||
      (rider->rider_power_w_valid &&
       !cycleiq_dbc_rider_rider_power_w_is_in_range(rider->rider_power_w))) {
    return false;
  }

  const struct cycleiq_dbc_rider_t raw = {
      .cadence_rpm = rider->cadence_rpm_valid
                         ? rider->cadence_rpm
                         : CYCLEIQ_DBC_RIDER_CADENCE_RPM_NA_CHOICE,
      .torque_dnm = rider->torque_dnm_valid
                        ? rider->torque_dnm
                        : CYCLEIQ_DBC_RIDER_TORQUE_DNM_NA_CHOICE,
      .rider_power_w = rider->rider_power_w_valid
                           ? rider->rider_power_w
                           : CYCLEIQ_DBC_RIDER_RIDER_POWER_W_NA_CHOICE,
      .pedalling = rider->pedalling,
      .backwards = rider->backwards,
  };
  cycleiq_frame_start(frame, CYCLEIQ_ID_RIDER);
  return cycleiq_dbc_rider_pack(frame->data, &raw, sizeof(frame->data)) > 0;
}

bool cycleiq_read_rider(const cycleiq_frame_t *frame, cycleiq_rider_t *rider) {
  struct cycleiq_dbc_rider_t raw;
  if (rider == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_RIDER) ||
      cycleiq_dbc_rider_unpack(&raw, frame->data, frame->len) != 0) {
    return false;
  }

  const bool cadence_valid =
      raw.cadence_rpm != CYCLEIQ_DBC_RIDER_CADENCE_RPM_NA_CHOICE;
  const bool torque_valid =
      raw.torque_dnm != CYCLEIQ_DBC_RIDER_TORQUE_DNM_NA_CHOICE;
  const bool power_valid =
      raw.rider_power_w != CYCLEIQ_DBC_RIDER_RIDER_POWER_W_NA_CHOICE;
  if ((cadence_valid &&
       !cycleiq_dbc_rider_cadence_rpm_is_in_range(raw.cadence_rpm)) ||
      (torque_valid &&
       !cycleiq_dbc_rider_torque_dnm_is_in_range(raw.torque_dnm)) ||
      (power_valid &&
       !cycleiq_dbc_rider_rider_power_w_is_in_range(raw.rider_power_w))) {
    return false;
  }

  rider->cadence_rpm_valid = cadence_valid;
  rider->cadence_rpm = cadence_valid ? raw.cadence_rpm : 0u;
  rider->torque_dnm_valid = torque_valid;
  rider->torque_dnm = torque_valid ? raw.torque_dnm : 0u;
  rider->rider_power_w_valid = power_valid;
  rider->rider_power_w = power_valid ? raw.rider_power_w : 0u;
  rider->pedalling = raw.pedalling != 0u;
  rider->backwards = raw.backwards != 0u;
  return true;
}

bool cycleiq_build_battery(cycleiq_frame_t *frame,
                           const cycleiq_battery_t *battery) {
  if (frame == NULL || battery == NULL ||
      (battery->soc_pct_valid &&
       !cycleiq_dbc_battery_soc_pct_is_in_range(battery->soc_pct)) ||
      !cycleiq_dbc_battery_voltage_cv_is_in_range(battery->voltage_cv)) {
    return false;
  }

  const struct cycleiq_dbc_battery_t raw = {
      .soc_pct = battery->soc_pct_valid ? battery->soc_pct
                                        : CYCLEIQ_DBC_BATTERY_SOC_PCT_NA_CHOICE,
      .voltage_cv = battery->voltage_cv,
  };
  cycleiq_frame_start(frame, CYCLEIQ_ID_BATTERY);
  return cycleiq_dbc_battery_pack(frame->data, &raw, sizeof(frame->data)) > 0;
}

bool cycleiq_read_battery(const cycleiq_frame_t *frame,
                          cycleiq_battery_t *battery) {
  struct cycleiq_dbc_battery_t raw;
  if (battery == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_BATTERY) ||
      cycleiq_dbc_battery_unpack(&raw, frame->data, frame->len) != 0) {
    return false;
  }

  const bool soc_valid = raw.soc_pct != CYCLEIQ_DBC_BATTERY_SOC_PCT_NA_CHOICE;
  if ((soc_valid && !cycleiq_dbc_battery_soc_pct_is_in_range(raw.soc_pct)) ||
      !cycleiq_dbc_battery_voltage_cv_is_in_range(raw.voltage_cv)) {
    return false;
  }

  battery->soc_pct_valid = soc_valid;
  battery->soc_pct = soc_valid ? raw.soc_pct : 0u;
  battery->voltage_cv = raw.voltage_cv;
  return true;
}

bool cycleiq_build_thermals(cycleiq_frame_t *frame,
                            const cycleiq_thermals_t *thermals) {
  if (frame == NULL || thermals == NULL ||
      (thermals->motor_c_valid &&
       !cycleiq_dbc_thermals_motor_c_is_in_range(thermals->motor_c)) ||
      (thermals->fet_c_valid &&
       !cycleiq_dbc_thermals_fet_c_is_in_range(thermals->fet_c))) {
    return false;
  }

  const struct cycleiq_dbc_thermals_t raw = {
      .motor_c = thermals->motor_c_valid
                     ? thermals->motor_c
                     : CYCLEIQ_DBC_THERMALS_MOTOR_C_NA_CHOICE,
      .fet_c = thermals->fet_c_valid ? thermals->fet_c
                                     : CYCLEIQ_DBC_THERMALS_FET_C_NA_CHOICE,
  };
  cycleiq_frame_start(frame, CYCLEIQ_ID_THERMALS);
  return cycleiq_dbc_thermals_pack(frame->data, &raw, sizeof(frame->data)) > 0;
}

bool cycleiq_read_thermals(const cycleiq_frame_t *frame,
                           cycleiq_thermals_t *thermals) {
  struct cycleiq_dbc_thermals_t raw;
  if (thermals == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_THERMALS) ||
      cycleiq_dbc_thermals_unpack(&raw, frame->data, frame->len) != 0) {
    return false;
  }

  const bool motor_valid =
      raw.motor_c != CYCLEIQ_DBC_THERMALS_MOTOR_C_NA_CHOICE;
  const bool fet_valid = raw.fet_c != CYCLEIQ_DBC_THERMALS_FET_C_NA_CHOICE;
  if ((motor_valid && !cycleiq_dbc_thermals_motor_c_is_in_range(raw.motor_c)) ||
      (fet_valid && !cycleiq_dbc_thermals_fet_c_is_in_range(raw.fet_c))) {
    return false;
  }

  thermals->motor_c_valid = motor_valid;
  thermals->motor_c = motor_valid ? raw.motor_c : 0;
  thermals->fet_c_valid = fet_valid;
  thermals->fet_c = fet_valid ? raw.fet_c : 0;
  return true;
}

bool cycleiq_build_counters(cycleiq_frame_t *frame,
                            const cycleiq_counters_t *counters) {
  if (frame == NULL || counters == NULL ||
      !cycleiq_dbc_counters_boot_id_is_in_range(counters->boot_id)) {
    return false;
  }

  struct cycleiq_dbc_counters_t raw = {
      .counter = counters->counter,
      .boot_id = counters->boot_id,
  };
  switch (counters->counter) {
  case CYCLEIQ_COUNTER_DISTANCE:
    raw.distance_m = counters->distance_m;
    break;
  case CYCLEIQ_COUNTER_ENERGY_DRAWN:
    raw.energy_drawn_mwh = counters->energy_drawn_mwh;
    break;
  case CYCLEIQ_COUNTER_ENERGY_REGEN:
    raw.energy_regen_mwh = counters->energy_regen_mwh;
    break;
  case CYCLEIQ_COUNTER_CHARGE_DRAWN:
    raw.charge_drawn_mah = counters->charge_drawn_mah;
    break;
  case CYCLEIQ_COUNTER_CHARGE_REGEN:
    raw.charge_regen_mah = counters->charge_regen_mah;
    break;
  default:
    return false;
  }
  cycleiq_frame_start(frame, CYCLEIQ_ID_COUNTERS);
  return cycleiq_dbc_counters_pack(frame->data, &raw, sizeof(frame->data)) > 0;
}

bool cycleiq_read_counters(const cycleiq_frame_t *frame,
                           cycleiq_counters_t *counters) {
  struct cycleiq_dbc_counters_t raw;
  if (counters == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_COUNTERS) ||
      cycleiq_dbc_counters_unpack(&raw, frame->data, frame->len) != 0 ||
      !cycleiq_dbc_counters_boot_id_is_in_range(raw.boot_id)) {
    return false;
  }

  switch (raw.counter) {
  case CYCLEIQ_COUNTER_DISTANCE:
    counters->distance_m = raw.distance_m;
    break;
  case CYCLEIQ_COUNTER_ENERGY_DRAWN:
    counters->energy_drawn_mwh = raw.energy_drawn_mwh;
    break;
  case CYCLEIQ_COUNTER_ENERGY_REGEN:
    counters->energy_regen_mwh = raw.energy_regen_mwh;
    break;
  case CYCLEIQ_COUNTER_CHARGE_DRAWN:
    counters->charge_drawn_mah = raw.charge_drawn_mah;
    break;
  case CYCLEIQ_COUNTER_CHARGE_REGEN:
    counters->charge_regen_mah = raw.charge_regen_mah;
    break;
  default:
    return false;
  }
  counters->counter = raw.counter;
  counters->boot_id = raw.boot_id;
  return true;
}

bool cycleiq_build_info(cycleiq_frame_t *frame, const cycleiq_info_t *info) {
  if (frame == NULL || info == NULL) {
    return false;
  }

  struct cycleiq_dbc_info_t raw = {.page = info->page};
  switch (info->page) {
  case CYCLEIQ_INFO_PAGE_PROTOCOL:
    if (!cycleiq_dbc_info_boot_id_is_in_range(info->boot_id)) {
      return false;
    }
    raw.proto_major = info->proto_major;
    raw.proto_minor = info->proto_minor;
    raw.hw_variant = info->hw_variant;
    raw.boot_id = info->boot_id;
    raw.param_layout = info->param_layout;
    break;
  case CYCLEIQ_INFO_PAGE_APP:
    if (!cycleiq_dbc_info_gear_count_is_in_range(info->gear_count)) {
      return false;
    }
    raw.app_major = info->app_major;
    raw.app_minor = info->app_minor;
    raw.app_patch = info->app_patch;
    raw.modes_available = info->modes_available;
    raw.gear_count = info->gear_count;
    raw.capabilities = info->capabilities;
    break;
  case CYCLEIQ_INFO_PAGE_PARAMS:
    raw.rider_param_id_end = info->rider_param_id_end;
    break;
  default:
    return false;
  }
  cycleiq_frame_start(frame, CYCLEIQ_ID_INFO);
  return cycleiq_dbc_info_pack(frame->data, &raw, sizeof(frame->data)) > 0;
}

bool cycleiq_read_info(const cycleiq_frame_t *frame, cycleiq_info_t *info) {
  struct cycleiq_dbc_info_t raw;
  if (info == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_INFO) ||
      cycleiq_dbc_info_unpack(&raw, frame->data, frame->len) != 0) {
    return false;
  }

  switch (raw.page) {
  case CYCLEIQ_INFO_PAGE_PROTOCOL:
    if (!cycleiq_dbc_info_boot_id_is_in_range(raw.boot_id)) {
      return false;
    }
    info->proto_major = raw.proto_major;
    info->proto_minor = raw.proto_minor;
    info->hw_variant = raw.hw_variant;
    info->boot_id = raw.boot_id;
    info->param_layout = raw.param_layout;
    break;
  case CYCLEIQ_INFO_PAGE_APP:
    if (!cycleiq_dbc_info_gear_count_is_in_range(raw.gear_count)) {
      return false;
    }
    info->app_major = raw.app_major;
    info->app_minor = raw.app_minor;
    info->app_patch = raw.app_patch;
    info->modes_available = raw.modes_available;
    info->gear_count = raw.gear_count;
    info->capabilities = raw.capabilities;
    break;
  case CYCLEIQ_INFO_PAGE_PARAMS:
    info->rider_param_id_end = raw.rider_param_id_end;
    break;
  default:
    return false;
  }
  info->page = raw.page;
  return true;
}

bool cycleiq_build_config_response(cycleiq_frame_t *frame,
                                   const cycleiq_config_response_t *response) {
  if (frame == NULL || response == NULL ||
      !cycleiq_dbc_config_response_txn_is_in_range(response->txn)) {
    return false;
  }

  struct cycleiq_dbc_config_response_t raw = {
      .txn = response->txn,
      .param_id = response->param_id,
      .status = response->status,
  };
  switch (response->op) {
  case CYCLEIQ_CONFIG_RESPONSE_OP_READ:
    raw.read_value = response->read_value;
    break;
  case CYCLEIQ_CONFIG_RESPONSE_OP_WRITE:
    raw.write_value = response->write_value;
    break;
  case CYCLEIQ_CONFIG_RESPONSE_OP_DESC_META:
    if ((unsigned)response->kind > CYCLEIQ_CONFIG_KIND_BOOL ||
        !cycleiq_dbc_config_response_decimals_is_in_range(response->decimals)) {
      return false;
    }
    raw.kind = (uint8_t)response->kind;
    raw.decimals = response->decimals;
    raw.unit = response->unit;
    raw.flags = response->flags;
    break;
  case CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MIN:
    raw.min = response->min;
    break;
  case CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MAX:
    raw.max = response->max;
    break;
  default:
    return false;
  }
  raw.op = (uint8_t)response->op;
  cycleiq_frame_start(frame, CYCLEIQ_ID_CONFIG_RESPONSE);
  return cycleiq_dbc_config_response_pack(frame->data, &raw,
                                          sizeof(frame->data)) > 0;
}

bool cycleiq_read_config_response(const cycleiq_frame_t *frame,
                                  cycleiq_config_response_t *response) {
  struct cycleiq_dbc_config_response_t raw;
  if (response == NULL ||
      !cycleiq_frame_is(frame, CYCLEIQ_ID_CONFIG_RESPONSE) ||
      cycleiq_dbc_config_response_unpack(&raw, frame->data, frame->len) != 0) {
    return false;
  }

  switch (raw.op) {
  case CYCLEIQ_CONFIG_RESPONSE_OP_READ:
    response->read_value = raw.read_value;
    break;
  case CYCLEIQ_CONFIG_RESPONSE_OP_WRITE:
    response->write_value = raw.write_value;
    break;
  case CYCLEIQ_CONFIG_RESPONSE_OP_DESC_META:
    if (!cycleiq_dbc_config_response_kind_is_in_range(raw.kind) ||
        !cycleiq_dbc_config_response_decimals_is_in_range(raw.decimals)) {
      return false;
    }
    response->kind = (cycleiq_config_kind_t)raw.kind;
    response->decimals = raw.decimals;
    response->unit = raw.unit;
    response->flags = raw.flags;
    break;
  case CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MIN:
    response->min = raw.min;
    break;
  case CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MAX:
    response->max = raw.max;
    break;
  default:
    return false;
  }
  response->op = (cycleiq_config_response_op_t)raw.op;
  response->txn = raw.txn;
  response->param_id = raw.param_id;
  response->status = raw.status;
  return true;
}

bool cycleiq_build_tuning_log(cycleiq_frame_t *frame,
                              const cycleiq_tuning_log_t *log) {
  if (frame == NULL || log == NULL) {
    return false;
  }

  struct cycleiq_dbc_tuning_log_t raw = {
      .page = log->page,
      .sample = log->sample,
  };
  switch (log->page) {
  case CYCLEIQ_TUNING_LOG_PAGE_INPUTS:
    if ((log->cadence_rpm_valid &&
         log->cadence_rpm == CYCLEIQ_DBC_TUNING_LOG_CADENCE_RPM_NA_CHOICE) ||
        (log->torque_dnm_valid &&
         log->torque_dnm == CYCLEIQ_DBC_TUNING_LOG_TORQUE_DNM_NA_CHOICE) ||
        (log->speed_ckph_valid &&
         log->speed_ckph == CYCLEIQ_DBC_TUNING_LOG_SPEED_CKPH_NA_CHOICE)) {
      return false;
    }
    raw.cadence_rpm = log->cadence_rpm_valid
                          ? log->cadence_rpm
                          : CYCLEIQ_DBC_TUNING_LOG_CADENCE_RPM_NA_CHOICE;
    raw.torque_dnm = log->torque_dnm_valid
                         ? log->torque_dnm
                         : CYCLEIQ_DBC_TUNING_LOG_TORQUE_DNM_NA_CHOICE;
    raw.speed_ckph = log->speed_ckph_valid
                         ? log->speed_ckph
                         : CYCLEIQ_DBC_TUNING_LOG_SPEED_CKPH_NA_CHOICE;
    raw.flags = log->flags;
    break;
  case CYCLEIQ_TUNING_LOG_PAGE_TARGETS:
    if (!cycleiq_dbc_tuning_log_f_e4_is_in_range(log->f_e4)) {
      return false;
    }
    raw.f_e4 = log->f_e4;
    raw.phase_target_da = log->phase_target_da;
    raw.battery_target_da = log->battery_target_da;
    break;
  case CYCLEIQ_TUNING_LOG_PAGE_OUTPUT:
    if (!cycleiq_dbc_tuning_log_limit_scale_e4_is_in_range(
            log->limit_scale_e4)) {
      return false;
    }
    raw.phase_cmd_da = log->phase_cmd_da;
    raw.limit_scale_e4 = log->limit_scale_e4;
    raw.bound = log->bound;
    raw.limit_reason = log->limit_reason;
    break;
  default:
    return false;
  }
  cycleiq_frame_start(frame, CYCLEIQ_ID_TUNING_LOG);
  return cycleiq_dbc_tuning_log_pack(frame->data, &raw, sizeof(frame->data)) >
         0;
}

bool cycleiq_read_tuning_log(const cycleiq_frame_t *frame,
                             cycleiq_tuning_log_t *log) {
  struct cycleiq_dbc_tuning_log_t raw;
  if (log == NULL || !cycleiq_frame_is(frame, CYCLEIQ_ID_TUNING_LOG) ||
      cycleiq_dbc_tuning_log_unpack(&raw, frame->data, frame->len) != 0) {
    return false;
  }

  switch (raw.page) {
  case CYCLEIQ_TUNING_LOG_PAGE_INPUTS:
    log->cadence_rpm_valid =
        raw.cadence_rpm != CYCLEIQ_DBC_TUNING_LOG_CADENCE_RPM_NA_CHOICE;
    log->cadence_rpm = log->cadence_rpm_valid ? raw.cadence_rpm : 0u;
    log->torque_dnm_valid =
        raw.torque_dnm != CYCLEIQ_DBC_TUNING_LOG_TORQUE_DNM_NA_CHOICE;
    log->torque_dnm = log->torque_dnm_valid ? raw.torque_dnm : 0u;
    log->speed_ckph_valid =
        raw.speed_ckph != CYCLEIQ_DBC_TUNING_LOG_SPEED_CKPH_NA_CHOICE;
    log->speed_ckph = log->speed_ckph_valid ? raw.speed_ckph : 0u;
    log->flags = raw.flags;
    break;
  case CYCLEIQ_TUNING_LOG_PAGE_TARGETS:
    if (!cycleiq_dbc_tuning_log_f_e4_is_in_range(raw.f_e4)) {
      return false;
    }
    log->f_e4 = raw.f_e4;
    log->phase_target_da = raw.phase_target_da;
    log->battery_target_da = raw.battery_target_da;
    break;
  case CYCLEIQ_TUNING_LOG_PAGE_OUTPUT:
    if (!cycleiq_dbc_tuning_log_limit_scale_e4_is_in_range(
            raw.limit_scale_e4)) {
      return false;
    }
    log->phase_cmd_da = raw.phase_cmd_da;
    log->limit_scale_e4 = raw.limit_scale_e4;
    log->bound = raw.bound;
    log->limit_reason = raw.limit_reason;
    break;
  default:
    return false;
  }
  log->page = raw.page;
  log->sample = raw.sample;
  return true;
}
