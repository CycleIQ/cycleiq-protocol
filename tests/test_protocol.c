#include "cycleiq_protocol.h"

#include <assert.h>
#include <stddef.h>
#include <string.h>

/* What a builder must overwrite completely, reserved bits included. */
static cycleiq_frame_t dirty_frame(void) {
  cycleiq_frame_t frame;
  memset(&frame, 0xFF, sizeof(frame));
  return frame;
}

static void assert_frame(const cycleiq_frame_t *frame, uint32_t id,
                         const uint8_t data[8]) {
  assert(frame->id == id);
  assert(frame->len == 8u);
  assert(memcmp(frame->data, data, 8u) == 0);
}

/* Takes a frame the reader accepts and breaks its ID and length. */
static void assert_reads_only(bool (*reads)(const cycleiq_frame_t *),
                              const cycleiq_frame_t *valid) {
  cycleiq_frame_t frame = *valid;
  assert(reads(&frame));
  assert(!reads(NULL));

  for (unsigned bit = 0u; bit < 32u; bit++) {
    frame.id = valid->id ^ ((uint32_t)1u << bit);
    assert(!reads(&frame));
  }
  frame.id = valid->id;

  for (unsigned len = 0u; len <= UINT8_MAX; len++) {
    frame.len = (uint8_t)len;
    assert(reads(&frame) == (len == 8u));
  }
}

static bool reads_heartbeat(const cycleiq_frame_t *frame) {
  cycleiq_heartbeat_t heartbeat;
  return cycleiq_read_heartbeat(frame, &heartbeat);
}

static void test_heartbeat(void) {
  const cycleiq_heartbeat_t typical = {.proto_major = 1u,
                                       .proto_minor = 2u,
                                       .seq = 200u,
                                       .esc_boot_id = 0xBEEFu};
  const uint8_t data[8] = {0x01, 0x02, 0xC8, 0xEF, 0xBE};
  cycleiq_frame_t frame = dirty_frame();
  cycleiq_heartbeat_t read;

  assert(cycleiq_build_heartbeat(&frame, &typical));
  assert_frame(&frame, 0x00C16A01u, data);
  assert_reads_only(reads_heartbeat, &frame);

  memset(&frame.data[5], 0xFF, 3u); /* reserved bits */
  assert(cycleiq_read_heartbeat(&frame, &read));
  assert(read.proto_major == 1u && read.proto_minor == 2u);
  assert(read.seq == 200u && read.esc_boot_id == 0xBEEFu);

  const cycleiq_heartbeat_t lowest = {0};
  assert(cycleiq_build_heartbeat(&frame, &lowest));
  assert(cycleiq_read_heartbeat(&frame, &read));
  assert(read.proto_major == 0u && read.proto_minor == 0u);
  assert(read.seq == 0u && read.esc_boot_id == 0u);

  const cycleiq_heartbeat_t highest = {.proto_major = 255u,
                                       .proto_minor = 255u,
                                       .seq = 255u,
                                       .esc_boot_id = 65535u};
  assert(cycleiq_build_heartbeat(&frame, &highest));
  assert(cycleiq_read_heartbeat(&frame, &read));
  assert(read.proto_major == 255u && read.proto_minor == 255u);
  assert(read.seq == 255u && read.esc_boot_id == 65535u);

  assert(!cycleiq_build_heartbeat(NULL, &typical));
  assert(!cycleiq_build_heartbeat(&frame, NULL));
  assert(!cycleiq_read_heartbeat(&frame, NULL));
}

static bool reads_off(const cycleiq_frame_t *frame) {
  cycleiq_off_t off;
  return cycleiq_read_off(frame, &off);
}

static void test_off(void) {
  const cycleiq_off_t typical = {.reason = CYCLEIQ_OFF_REASON_DISPLAY_AUTO_OFF};
  const uint8_t data[8] = {0x01};
  cycleiq_frame_t frame = dirty_frame();
  cycleiq_off_t read;

  assert(cycleiq_build_off(&frame, &typical));
  assert_frame(&frame, 0x00C16A02u, data);
  assert_reads_only(reads_off, &frame);

  memset(&frame.data[1], 0xFF, 7u); /* reserved bits */
  assert(cycleiq_read_off(&frame, &read));
  assert(read.reason == CYCLEIQ_OFF_REASON_DISPLAY_AUTO_OFF);

  /* An open enum: every value passes, known or not. */
  for (unsigned reason = 0u; reason <= UINT8_MAX; reason++) {
    const cycleiq_off_t off = {.reason = (uint8_t)reason};
    assert(cycleiq_build_off(&frame, &off));
    assert(cycleiq_read_off(&frame, &read));
    assert(read.reason == reason);
  }

  assert(!cycleiq_build_off(NULL, &typical));
  assert(!cycleiq_build_off(&frame, NULL));
  assert(!cycleiq_read_off(&frame, NULL));
}

static bool reads_command(const cycleiq_frame_t *frame) {
  cycleiq_command_t command;
  return cycleiq_read_command(frame, &command);
}

static void test_command(void) {
  const cycleiq_command_t typical = {.seq = 7u,
                                     .cmd = CYCLEIQ_COMMAND_SET_MODE,
                                     .arg = CYCLEIQ_ASSIST_MODE_TORQUE};
  const uint8_t data[8] = {0x07, 0x03, 0x01};
  cycleiq_frame_t frame = dirty_frame();
  cycleiq_command_t read;

  assert(cycleiq_build_command(&frame, &typical));
  assert_frame(&frame, 0x00C16A03u, data);
  assert_reads_only(reads_command, &frame);

  memset(&frame.data[3], 0xFF, 5u); /* reserved bits */
  assert(cycleiq_read_command(&frame, &read));
  assert(read.seq == 7u && read.cmd == CYCLEIQ_COMMAND_SET_MODE);
  assert(read.arg == CYCLEIQ_ASSIST_MODE_TORQUE);

  const cycleiq_command_t lowest = {.seq = 1u, .cmd = 0u, .arg = 0u};
  assert(cycleiq_build_command(&frame, &lowest));
  assert(cycleiq_read_command(&frame, &read));
  assert(read.seq == 1u && read.cmd == 0u && read.arg == 0u);

  const cycleiq_command_t highest = {.seq = 255u, .cmd = 255u, .arg = 255u};
  assert(cycleiq_build_command(&frame, &highest));
  assert(cycleiq_read_command(&frame, &read));
  assert(read.seq == 255u && read.cmd == 255u && read.arg == 255u);

  assert(!cycleiq_build_command(NULL, &typical));
  assert(!cycleiq_build_command(&frame, NULL));
  assert(!cycleiq_read_command(&frame, NULL));
}

static void test_command_seq_zero_is_rejected(void) {
  const cycleiq_command_t seq_zero = {.seq = 0u,
                                      .cmd = CYCLEIQ_COMMAND_GEAR_UP};
  const cycleiq_frame_t before = dirty_frame();
  cycleiq_frame_t frame = before;
  assert(!cycleiq_build_command(&frame, &seq_zero));
  assert(frame.id == before.id && frame.len == before.len);
  assert(memcmp(frame.data, before.data, sizeof(frame.data)) == 0);

  const uint8_t data[8] = {0x00, 0x01};
  cycleiq_command_t read = {.seq = 9u, .cmd = 9u, .arg = 9u};
  assert(cycleiq_frame_from_can(&frame, CYCLEIQ_ID_COMMAND, data, 8u));
  assert(!cycleiq_read_command(&frame, &read));
  assert(read.seq == 9u && read.cmd == 9u && read.arg == 9u);
}

static bool reads_walk(const cycleiq_frame_t *frame) {
  cycleiq_walk_t walk;
  return cycleiq_read_walk(frame, &walk);
}

static void test_walk(void) {
  const cycleiq_walk_t typical = {.counter = 131u};
  const uint8_t data[8] = {0x83};
  cycleiq_frame_t frame = dirty_frame();
  cycleiq_walk_t read;

  assert(cycleiq_build_walk(&frame, &typical));
  assert_frame(&frame, 0x00C16A04u, data);
  assert_reads_only(reads_walk, &frame);

  memset(&frame.data[1], 0xFF, 7u); /* reserved bits */
  assert(cycleiq_read_walk(&frame, &read));
  assert(read.counter == 131u);

  for (unsigned counter = 0u; counter <= UINT8_MAX; counter++) {
    const cycleiq_walk_t walk = {.counter = (uint8_t)counter};
    assert(cycleiq_build_walk(&frame, &walk));
    assert(cycleiq_read_walk(&frame, &read));
    assert(read.counter == counter);
  }

  assert(!cycleiq_build_walk(NULL, &typical));
  assert(!cycleiq_build_walk(&frame, NULL));
  assert(!cycleiq_read_walk(&frame, NULL));
}

/* After a builder refused its input. */
static void assert_still_dirty(const cycleiq_frame_t *frame) {
  const cycleiq_frame_t before = dirty_frame();
  assert(memcmp(frame, &before, sizeof(before)) == 0);
}

static void put_u16(uint8_t *data, unsigned value) {
  data[0] = (uint8_t)(value & 0xFFu);
  data[1] = (uint8_t)(value >> 8);
}

static bool reads_state(const cycleiq_frame_t *frame) {
  cycleiq_state_t state;
  return cycleiq_read_state(frame, &state);
}

static const cycleiq_state_t typical_state = {
    .gear = 3u,
    .mode = CYCLEIQ_ASSIST_MODE_TORQUE,
    .ride_mode = CYCLEIQ_RIDE_MODE_MOUNTAIN,
    .brake = true,
    .power_state = CYCLEIQ_POWER_STATE_READY,
    .limit_reason = CYCLEIQ_LIMIT_REASON_MOTOR_TEMP_UNKNOWN,
    .faults = 0x8000u | CYCLEIQ_FAULT_VESC_FAULT,
    .vesc_fault = 5u,
    .cmd_seq = 200u,
    .cmd_result = CYCLEIQ_COMMAND_RESULT_OUTSIDE_WINDOW};

static void test_state(void) {
  const uint8_t data[8] = {0x13, 0x49, 0x09, 0x20, 0x80, 0x05, 0xC8, 0x04};
  cycleiq_frame_t frame = dirty_frame();
  cycleiq_state_t read;

  assert(cycleiq_build_state(&frame, &typical_state));
  assert_frame(&frame, 0x01C16B10u, data);
  assert_reads_only(reads_state, &frame);

  frame.data[7] |= 0xF0u; /* reserved bits */
  assert(cycleiq_read_state(&frame, &read));
  assert(read.gear == 3u && read.mode == CYCLEIQ_ASSIST_MODE_TORQUE);
  assert(read.ride_mode == CYCLEIQ_RIDE_MODE_MOUNTAIN);
  assert(!read.walk_active && read.brake && !read.throttle);
  assert(read.power_state == CYCLEIQ_POWER_STATE_READY);
  assert(read.limit_reason == CYCLEIQ_LIMIT_REASON_MOTOR_TEMP_UNKNOWN);
  assert(read.faults == 0x8020u && read.vesc_fault == 5u);
  assert(read.cmd_seq == 200u);
  assert(read.cmd_result == CYCLEIQ_COMMAND_RESULT_OUTSIDE_WINDOW);

  assert(!cycleiq_build_state(NULL, &typical_state));
  assert(!cycleiq_build_state(&frame, NULL));
  assert(!cycleiq_read_state(&frame, NULL));
}

/* Byte 1 holds the closed enums and the flags. */
static void test_state_modes_and_flags(void) {
  cycleiq_frame_t frame;
  assert(cycleiq_build_state(&frame, &typical_state));

  for (unsigned byte = 0u; byte <= UINT8_MAX; byte++) {
    const unsigned ride_mode = byte & 3u;
    const unsigned power_state = byte >> 5;
    cycleiq_state_t before;
    cycleiq_state_t read;
    memset(&before, 0xAA, sizeof(before));
    memset(&read, 0xAA, sizeof(read));

    frame.data[1] = (uint8_t)byte;
    if (ride_mode > 1u || power_state > 5u) {
      assert(!cycleiq_read_state(&frame, &read));
      assert(memcmp(&read, &before, sizeof(read)) == 0);
      continue;
    }
    assert(cycleiq_read_state(&frame, &read));
    assert((unsigned)read.ride_mode == ride_mode);
    assert(read.walk_active == ((byte & 0x04u) != 0u));
    assert(read.brake == ((byte & 0x08u) != 0u));
    assert(read.throttle == ((byte & 0x10u) != 0u));
    assert((unsigned)read.power_state == power_state);

    cycleiq_frame_t rebuilt;
    assert(cycleiq_build_state(&rebuilt, &read));
    assert(rebuilt.data[1] == byte);
  }

  /* 256 and 257 are valid values once cut to 8 bits. */
  static const unsigned bad_ride_modes[] = {2u, 3u, 255u, 256u, 257u};
  static const unsigned bad_power_states[] = {6u, 7u, 255u, 256u, 257u};
  for (size_t i = 0u; i < 5u; i++) {
    cycleiq_state_t state = typical_state;
    state.ride_mode = (cycleiq_ride_mode_t)bad_ride_modes[i];
    frame = dirty_frame();
    assert(!cycleiq_build_state(&frame, &state));
    assert_still_dirty(&frame);

    state = typical_state;
    state.power_state = (cycleiq_power_state_t)bad_power_states[i];
    assert(!cycleiq_build_state(&frame, &state));
    assert_still_dirty(&frame);
  }
}

/* Open enums and bit fields: every value that fits passes, known or not. */
static void test_state_open_fields(void) {
  for (unsigned value = 0u; value <= UINT16_MAX; value++) {
    cycleiq_state_t state = typical_state;
    cycleiq_state_t read;
    cycleiq_frame_t frame;
    state.gear = (uint8_t)(value & 0xFu);
    state.mode = (uint8_t)((value >> 4) & 0xFu);
    state.cmd_result = (uint8_t)((value >> 8) & 0xFu);
    state.faults = (uint16_t)value;
    state.limit_reason = (uint8_t)(value & 0xFFu);
    state.vesc_fault = (uint8_t)(value >> 8);
    state.cmd_seq = (uint8_t)(255u - (value & 0xFFu));

    assert(cycleiq_build_state(&frame, &state));
    assert(cycleiq_read_state(&frame, &read));
    assert(read.gear == state.gear && read.mode == state.mode);
    assert(read.cmd_result == state.cmd_result);
    assert(read.faults == state.faults);
    assert(read.limit_reason == state.limit_reason);
    assert(read.vesc_fault == state.vesc_fault);
    assert(read.cmd_seq == state.cmd_seq);
  }

  /* 4-bit fields: a larger value doesn't fit. */
  for (unsigned value = 16u; value <= UINT8_MAX; value++) {
    cycleiq_frame_t frame = dirty_frame();
    cycleiq_state_t state = typical_state;
    state.gear = (uint8_t)value;
    assert(!cycleiq_build_state(&frame, &state));
    state = typical_state;
    state.mode = (uint8_t)value;
    assert(!cycleiq_build_state(&frame, &state));
    state = typical_state;
    state.cmd_result = (uint8_t)value;
    assert(!cycleiq_build_state(&frame, &state));
    assert_still_dirty(&frame);
  }
}

static bool reads_live(const cycleiq_frame_t *frame) {
  cycleiq_live_t live;
  return cycleiq_read_live(frame, &live);
}

static void test_live(void) {
  const cycleiq_live_t typical = {.speed_ckph_valid = true,
                                  .speed_ckph = 2534u,
                                  .power_w = -200,
                                  .battery_current_da = -37,
                                  .motor_current_da = 412};
  const uint8_t data[8] = {0xE6, 0x09, 0x38, 0xFF, 0xDB, 0xFF, 0x9C, 0x01};
  cycleiq_frame_t frame = dirty_frame();
  cycleiq_live_t read;

  assert(cycleiq_build_live(&frame, &typical));
  assert_frame(&frame, 0x02C16B11u, data);
  assert_reads_only(reads_live, &frame);
  assert(cycleiq_read_live(&frame, &read));
  assert(read.speed_ckph_valid && read.speed_ckph == 2534u);
  assert(read.power_w == -200 && read.battery_current_da == -37);
  assert(read.motor_current_da == 412);

  const cycleiq_live_t extremes = {.speed_ckph_valid = true,
                                   .speed_ckph = 0u,
                                   .power_w = INT16_MIN,
                                   .battery_current_da = INT16_MAX,
                                   .motor_current_da = INT16_MIN};
  assert(cycleiq_build_live(&frame, &extremes));
  assert(cycleiq_read_live(&frame, &read));
  assert(read.speed_ckph_valid && read.speed_ckph == 0u);
  assert(read.power_w == INT16_MIN && read.battery_current_da == INT16_MAX);
  assert(read.motor_current_da == INT16_MIN);

  assert(!cycleiq_build_live(NULL, &typical));
  assert(!cycleiq_build_live(&frame, NULL));
  assert(!cycleiq_read_live(&frame, NULL));
}

static void test_live_speed_range(void) {
  for (unsigned speed = 0u; speed <= UINT16_MAX; speed++) {
    cycleiq_live_t live = {.speed_ckph_valid = true,
                           .speed_ckph = (uint16_t)speed,
                           .power_w = 250};
    cycleiq_live_t before;
    cycleiq_live_t read;
    cycleiq_frame_t frame = dirty_frame();
    memset(&before, 0xAA, sizeof(before));
    memset(&read, 0xAA, sizeof(read));

    assert(cycleiq_build_live(&frame, &live) == (speed <= 15000u));
    if (speed > 15000u) {
      assert_still_dirty(&frame);
    }

    /* Not available: whatever is in the field, the NA value is sent. */
    live.speed_ckph_valid = false;
    assert(cycleiq_build_live(&frame, &live));
    assert(frame.data[0] == 0xFFu && frame.data[1] == 0xFFu);

    put_u16(&frame.data[0], speed);
    if (speed <= 15000u) {
      assert(cycleiq_read_live(&frame, &read));
      assert(read.speed_ckph_valid && read.speed_ckph == speed);
    } else if (speed == 65535u) {
      assert(cycleiq_read_live(&frame, &read));
      assert(!read.speed_ckph_valid && read.speed_ckph == 0u);
      assert(read.power_w == 250);
    } else {
      assert(!cycleiq_read_live(&frame, &read));
      assert(memcmp(&read, &before, sizeof(read)) == 0);
    }
  }
}

static bool reads_rider(const cycleiq_frame_t *frame) {
  cycleiq_rider_t rider;
  return cycleiq_read_rider(frame, &rider);
}

static const cycleiq_rider_t typical_rider = {.cadence_rpm_valid = true,
                                              .cadence_rpm = 80u,
                                              .torque_dnm_valid = true,
                                              .torque_dnm = 325u,
                                              .rider_power_w_valid = true,
                                              .rider_power_w = 1234u,
                                              .pedalling = true};

static void test_rider(void) {
  const uint8_t data[8] = {0x50, 0x45, 0x01, 0xD2, 0x04, 0x01};
  cycleiq_frame_t frame = dirty_frame();
  cycleiq_rider_t read;

  assert(cycleiq_build_rider(&frame, &typical_rider));
  assert_frame(&frame, 0x03C16B12u, data);
  assert_reads_only(reads_rider, &frame);

  frame.data[5] |= 0xFCu; /* reserved bits */
  memset(&frame.data[6], 0xFF, 2u);
  assert(cycleiq_read_rider(&frame, &read));
  assert(read.cadence_rpm_valid && read.cadence_rpm == 80u);
  assert(read.torque_dnm_valid && read.torque_dnm == 325u);
  assert(read.rider_power_w_valid && read.rider_power_w == 1234u);
  assert(read.pedalling && !read.backwards);

  const cycleiq_rider_t backwards = {.backwards = true};
  const uint8_t nothing_available[8] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x02};
  assert(cycleiq_build_rider(&frame, &backwards));
  assert_frame(&frame, 0x03C16B12u, nothing_available);
  assert(cycleiq_read_rider(&frame, &read));
  assert(!read.cadence_rpm_valid && !read.torque_dnm_valid);
  assert(!read.rider_power_w_valid);
  assert(!read.pedalling && read.backwards);

  assert(!cycleiq_build_rider(NULL, &typical_rider));
  assert(!cycleiq_build_rider(&frame, NULL));
  assert(!cycleiq_read_rider(&frame, NULL));
}

static void test_rider_ranges(void) {
  cycleiq_rider_t before;
  memset(&before, 0xAA, sizeof(before));

  for (unsigned cadence = 0u; cadence <= UINT8_MAX; cadence++) {
    cycleiq_rider_t rider = typical_rider;
    cycleiq_rider_t read;
    cycleiq_frame_t frame = dirty_frame();
    memset(&read, 0xAA, sizeof(read));

    rider.cadence_rpm = (uint8_t)cadence;
    assert(cycleiq_build_rider(&frame, &rider) == (cadence <= 250u));
    if (cadence > 250u) {
      assert_still_dirty(&frame);
    }
    rider.cadence_rpm_valid = false;
    assert(cycleiq_build_rider(&frame, &rider));
    assert(frame.data[0] == 0xFFu);

    frame.data[0] = (uint8_t)cadence;
    if (cadence <= 250u || cadence == 255u) {
      assert(cycleiq_read_rider(&frame, &read));
      assert(read.cadence_rpm_valid == (cadence <= 250u));
      assert(read.cadence_rpm == (cadence <= 250u ? cadence : 0u));
      assert(read.torque_dnm_valid && read.torque_dnm == 325u);
      assert(read.rider_power_w_valid && read.rider_power_w == 1234u);
    } else {
      assert(!cycleiq_read_rider(&frame, &read));
      assert(memcmp(&read, &before, sizeof(read)) == 0);
    }
  }

  /* Torque and rider power have the same range and NA value. */
  for (unsigned value = 0u; value <= UINT16_MAX; value++) {
    const bool in_range = value <= 5000u;
    cycleiq_rider_t torque = typical_rider;
    cycleiq_rider_t power = typical_rider;
    cycleiq_rider_t read;
    cycleiq_frame_t torque_frame = dirty_frame();
    cycleiq_frame_t power_frame = dirty_frame();
    memset(&read, 0xAA, sizeof(read));

    torque.torque_dnm = (uint16_t)value;
    power.rider_power_w = (uint16_t)value;
    assert(cycleiq_build_rider(&torque_frame, &torque) == in_range);
    assert(cycleiq_build_rider(&power_frame, &power) == in_range);
    if (!in_range) {
      assert_still_dirty(&torque_frame);
      assert_still_dirty(&power_frame);
    }
    torque.torque_dnm_valid = false;
    power.rider_power_w_valid = false;
    assert(cycleiq_build_rider(&torque_frame, &torque));
    assert(cycleiq_build_rider(&power_frame, &power));
    assert(torque_frame.data[1] == 0xFFu && torque_frame.data[2] == 0xFFu);
    assert(power_frame.data[3] == 0xFFu && power_frame.data[4] == 0xFFu);

    put_u16(&torque_frame.data[1], value);
    put_u16(&power_frame.data[3], value);
    if (in_range || value == 65535u) {
      assert(cycleiq_read_rider(&torque_frame, &read));
      assert(read.torque_dnm_valid == in_range);
      assert(read.torque_dnm == (in_range ? value : 0u));
      assert(read.cadence_rpm_valid && read.rider_power_w_valid);
      assert(cycleiq_read_rider(&power_frame, &read));
      assert(read.rider_power_w_valid == in_range);
      assert(read.rider_power_w == (in_range ? value : 0u));
      assert(read.cadence_rpm_valid && read.torque_dnm_valid);
    } else {
      assert(!cycleiq_read_rider(&torque_frame, &read));
      assert(!cycleiq_read_rider(&power_frame, &read));
      assert(memcmp(&read, &before, sizeof(read)) == 0);
    }
  }
}

static bool reads_battery(const cycleiq_frame_t *frame) {
  cycleiq_battery_t battery;
  return cycleiq_read_battery(frame, &battery);
}

static void test_battery(void) {
  const cycleiq_battery_t typical = {
      .soc_pct_valid = true, .soc_pct = 87u, .voltage_cv = 5234u};
  const uint8_t data[8] = {0x57, 0x72, 0x14};
  cycleiq_frame_t frame = dirty_frame();
  cycleiq_battery_t read;

  assert(cycleiq_build_battery(&frame, &typical));
  assert_frame(&frame, 0x03C16B13u, data);
  assert_reads_only(reads_battery, &frame);

  memset(&frame.data[3], 0xFF, 5u); /* reserved bits */
  assert(cycleiq_read_battery(&frame, &read));
  assert(read.soc_pct_valid && read.soc_pct == 87u);
  assert(read.voltage_cv == 5234u);

  assert(!cycleiq_build_battery(NULL, &typical));
  assert(!cycleiq_build_battery(&frame, NULL));
  assert(!cycleiq_read_battery(&frame, NULL));
}

static void test_battery_ranges(void) {
  cycleiq_battery_t before;
  memset(&before, 0xAA, sizeof(before));

  for (unsigned soc = 0u; soc <= UINT8_MAX; soc++) {
    cycleiq_battery_t battery = {
        .soc_pct_valid = true, .soc_pct = (uint8_t)soc, .voltage_cv = 5234u};
    cycleiq_battery_t read;
    cycleiq_frame_t frame = dirty_frame();
    memset(&read, 0xAA, sizeof(read));

    assert(cycleiq_build_battery(&frame, &battery) == (soc <= 100u));
    if (soc > 100u) {
      assert_still_dirty(&frame);
    }
    battery.soc_pct_valid = false;
    assert(cycleiq_build_battery(&frame, &battery));
    assert(frame.data[0] == 0xFFu);

    frame.data[0] = (uint8_t)soc;
    if (soc <= 100u || soc == 255u) {
      assert(cycleiq_read_battery(&frame, &read));
      assert(read.soc_pct_valid == (soc <= 100u));
      assert(read.soc_pct == (soc <= 100u ? soc : 0u));
      assert(read.voltage_cv == 5234u);
    } else {
      assert(!cycleiq_read_battery(&frame, &read));
      assert(memcmp(&read, &before, sizeof(read)) == 0);
    }
  }

  /* Voltage has no NA value: 65535 is out of range like the rest. */
  for (unsigned voltage = 0u; voltage <= UINT16_MAX; voltage++) {
    cycleiq_battery_t battery = {
        .soc_pct_valid = true, .soc_pct = 87u, .voltage_cv = (uint16_t)voltage};
    cycleiq_battery_t read;
    cycleiq_frame_t frame = dirty_frame();
    memset(&read, 0xAA, sizeof(read));

    assert(cycleiq_build_battery(&frame, &battery) == (voltage <= 20000u));
    if (voltage > 20000u) {
      assert_still_dirty(&frame);
    }

    battery.voltage_cv = 0u;
    assert(cycleiq_build_battery(&frame, &battery));
    put_u16(&frame.data[1], voltage);
    if (voltage <= 20000u) {
      assert(cycleiq_read_battery(&frame, &read));
      assert(read.voltage_cv == voltage);
    } else {
      assert(!cycleiq_read_battery(&frame, &read));
      assert(memcmp(&read, &before, sizeof(read)) == 0);
    }
  }
}

static bool reads_thermals(const cycleiq_frame_t *frame) {
  cycleiq_thermals_t thermals;
  return cycleiq_read_thermals(frame, &thermals);
}

static const cycleiq_thermals_t typical_thermals = {
    .motor_c_valid = true, .motor_c = -12, .fet_c_valid = true, .fet_c = 45};

static void test_thermals(void) {
  const uint8_t data[8] = {0xF4, 0x2D};
  cycleiq_frame_t frame = dirty_frame();
  cycleiq_thermals_t read;

  assert(cycleiq_build_thermals(&frame, &typical_thermals));
  assert_frame(&frame, 0x03C16B14u, data);
  assert_reads_only(reads_thermals, &frame);

  memset(&frame.data[2], 0xFF, 6u); /* reserved bits */
  assert(cycleiq_read_thermals(&frame, &read));
  assert(read.motor_c_valid && read.motor_c == -12);
  assert(read.fet_c_valid && read.fet_c == 45);

  assert(!cycleiq_build_thermals(NULL, &typical_thermals));
  assert(!cycleiq_build_thermals(&frame, NULL));
  assert(!cycleiq_read_thermals(&frame, NULL));
}

static void test_thermals_ranges(void) {
  cycleiq_thermals_t before;
  memset(&before, 0xAA, sizeof(before));

  for (int temp = INT8_MIN; temp <= INT8_MAX; temp++) {
    const bool in_range = temp >= -40;
    cycleiq_thermals_t motor = typical_thermals;
    cycleiq_thermals_t fet = typical_thermals;
    cycleiq_thermals_t read;
    cycleiq_frame_t motor_frame = dirty_frame();
    cycleiq_frame_t fet_frame = dirty_frame();
    memset(&read, 0xAA, sizeof(read));

    motor.motor_c = (int8_t)temp;
    fet.fet_c = (int8_t)temp;
    assert(cycleiq_build_thermals(&motor_frame, &motor) == in_range);
    assert(cycleiq_build_thermals(&fet_frame, &fet) == in_range);
    if (!in_range) {
      assert_still_dirty(&motor_frame);
      assert_still_dirty(&fet_frame);
    }
    motor.motor_c_valid = false;
    fet.fet_c_valid = false;
    assert(cycleiq_build_thermals(&motor_frame, &motor));
    assert(cycleiq_build_thermals(&fet_frame, &fet));
    assert(motor_frame.data[0] == 0x80u && motor_frame.data[1] == 0x2Du);
    assert(fet_frame.data[0] == 0xF4u && fet_frame.data[1] == 0x80u);

    motor_frame.data[0] = (uint8_t)temp;
    fet_frame.data[1] = (uint8_t)temp;
    if (in_range || temp == -128) {
      assert(cycleiq_read_thermals(&motor_frame, &read));
      assert(read.motor_c_valid == in_range);
      assert(read.motor_c == (in_range ? temp : 0));
      assert(read.fet_c_valid && read.fet_c == 45);
      assert(cycleiq_read_thermals(&fet_frame, &read));
      assert(read.fet_c_valid == in_range);
      assert(read.fet_c == (in_range ? temp : 0));
      assert(read.motor_c_valid && read.motor_c == -12);
    } else {
      assert(!cycleiq_read_thermals(&motor_frame, &read));
      assert(!cycleiq_read_thermals(&fet_frame, &read));
      assert(memcmp(&read, &before, sizeof(read)) == 0);
    }
  }
}

static void test_ids(void) {
  /* The agreed IDs, written out so that a wrong constant fails. */
  static const struct {
    uint32_t agreed;
    uint32_t id;
    cycleiq_msg_t msg;
  } messages[] = {
      {0x00C16A01u, CYCLEIQ_ID_HEARTBEAT, CYCLEIQ_MSG_HEARTBEAT},
      {0x00C16A02u, CYCLEIQ_ID_OFF, CYCLEIQ_MSG_OFF},
      {0x00C16A03u, CYCLEIQ_ID_COMMAND, CYCLEIQ_MSG_COMMAND},
      {0x00C16A04u, CYCLEIQ_ID_WALK, CYCLEIQ_MSG_WALK},
      {0x01C16B10u, CYCLEIQ_ID_STATE, CYCLEIQ_MSG_STATE},
      {0x02C16B11u, CYCLEIQ_ID_LIVE, CYCLEIQ_MSG_LIVE},
      {0x03C16B12u, CYCLEIQ_ID_RIDER, CYCLEIQ_MSG_RIDER},
      {0x03C16B13u, CYCLEIQ_ID_BATTERY, CYCLEIQ_MSG_BATTERY},
      {0x03C16B14u, CYCLEIQ_ID_THERMALS, CYCLEIQ_MSG_THERMALS},
      {0x03C16B15u, CYCLEIQ_ID_COUNTERS, CYCLEIQ_MSG_COUNTERS},
      {0x03C16B16u, CYCLEIQ_ID_INFO, CYCLEIQ_MSG_INFO},
      {0x04C16A30u, CYCLEIQ_ID_CONFIG_REQUEST, CYCLEIQ_MSG_CONFIG_REQUEST},
      {0x04C16B31u, CYCLEIQ_ID_CONFIG_RESPONSE, CYCLEIQ_MSG_CONFIG_RESPONSE},
      {0x06C16B40u, CYCLEIQ_ID_TUNING_LOG, CYCLEIQ_MSG_TUNING_LOG},
  };

  for (size_t i = 0u; i < sizeof(messages) / sizeof(messages[0]); i++) {
    assert(messages[i].id == messages[i].agreed);
    assert(cycleiq_msg_of(messages[i].agreed) == messages[i].msg);
  }
}

static void test_other_ids_are_unknown(void) {
  /* Every v0.1.0 ID (0x6Axx, 0x6Bxx), and every VESC packet up to 0xFF for
   * every controller: id = (packet << 8) | controller. */
  for (uint32_t id = 0u; id <= 0xFFFFu; id++) {
    assert(cycleiq_msg_of(id) == CYCLEIQ_MSG_UNKNOWN);
  }

  static const uint32_t in_no_message[] = {
      0x00C16A00u, /* message 0 */
      0x00C16A05u, /* not assigned */
      0x00C16B01u, /* a heartbeat from the ESC */
      0x03C16B11u, /* live at another priority */
      0x02C06B11u, /* live outside the 0xC1 block */
      0x82C16B11u, /* live with a driver's flag in bit 31 */
      UINT32_MAX,
  };
  for (size_t i = 0u; i < sizeof(in_no_message) / sizeof(in_no_message[0]);
       i++) {
    assert(cycleiq_msg_of(in_no_message[i]) == CYCLEIQ_MSG_UNKNOWN);
  }
}

static void test_frame_from_can(void) {
  const uint8_t data[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  const uint8_t first_two[8] = {1, 2};
  cycleiq_frame_t frame = dirty_frame();

  assert(cycleiq_frame_from_can(&frame, 0x123u, data, 8u));
  assert_frame(&frame, 0x123u, data);

  assert(cycleiq_frame_from_can(&frame, 0x123u, data, 2u));
  assert(frame.len == 2u);
  assert(memcmp(frame.data, first_two, 8u) == 0);

  assert(cycleiq_frame_from_can(&frame, 0x123u, NULL, 0u));
  assert(frame.len == 0u);

  assert(!cycleiq_frame_from_can(&frame, 0x123u, data, 9u));
  assert(!cycleiq_frame_from_can(&frame, 0x123u, NULL, 1u));
  assert(!cycleiq_frame_from_can(NULL, 0x123u, data, 8u));
}

int main(void) {
  test_heartbeat();
  test_off();
  test_command();
  test_command_seq_zero_is_rejected();
  test_walk();
  test_state();
  test_state_modes_and_flags();
  test_state_open_fields();
  test_live();
  test_live_speed_range();
  test_rider();
  test_rider_ranges();
  test_battery();
  test_battery_ranges();
  test_thermals();
  test_thermals_ranges();
  test_ids();
  test_other_ids_are_unknown();
  test_frame_from_can();
  return 0;
}
