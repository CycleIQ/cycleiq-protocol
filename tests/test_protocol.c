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

static bool reads_counters(const cycleiq_frame_t *frame) {
  cycleiq_counters_t counters;
  return cycleiq_read_counters(frame, &counters);
}

/* Every page's field, each with its own value. */
static const cycleiq_counters_t typical_counters = {
    .boot_id = 0xBEEFu,
    .distance_m = 0x12345678u,
    .energy_drawn_mwh = 0x89ABCDEFu,
    .energy_regen_mwh = 1234567u,
    .charge_drawn_mah = 54321u,
    .charge_regen_mah = UINT32_MAX};

static void test_counters(void) {
  static const uint8_t pages[5][8] = {
      {0x00, 0xEF, 0xBE, 0x78, 0x56, 0x34, 0x12},
      {0x01, 0xEF, 0xBE, 0xEF, 0xCD, 0xAB, 0x89},
      {0x02, 0xEF, 0xBE, 0x87, 0xD6, 0x12, 0x00},
      {0x03, 0xEF, 0xBE, 0x31, 0xD4, 0x00, 0x00},
      {0x04, 0xEF, 0xBE, 0xFF, 0xFF, 0xFF, 0xFF},
  };
  cycleiq_frame_t frame;
  /* Not zeros: a reader that sets another page's field must show. */
  cycleiq_counters_t read = {.distance_m = 11u,
                             .energy_drawn_mwh = 22u,
                             .energy_regen_mwh = 33u,
                             .charge_drawn_mah = 44u,
                             .charge_regen_mah = 55u};

  for (unsigned page = 0u; page < 5u; page++) {
    cycleiq_counters_t counters = typical_counters;
    counters.counter = (uint8_t)page;
    frame = dirty_frame();
    assert(cycleiq_build_counters(&frame, &counters));
    assert_frame(&frame, 0x03C16B15u, pages[page]);
    assert_reads_only(reads_counters, &frame);

    frame.data[7] = 0xFFu; /* reserved bits */
    assert(cycleiq_read_counters(&frame, &read));
    assert(read.counter == page && read.boot_id == 0xBEEFu);
    /* This page's field is set, the later pages' aren't yet. */
    assert(read.distance_m == typical_counters.distance_m);
    assert(read.energy_drawn_mwh ==
           (page >= 1u ? typical_counters.energy_drawn_mwh : 22u));
    assert(read.energy_regen_mwh ==
           (page >= 2u ? typical_counters.energy_regen_mwh : 33u));
    assert(read.charge_drawn_mah ==
           (page >= 3u ? typical_counters.charge_drawn_mah : 44u));
    assert(read.charge_regen_mah ==
           (page >= 4u ? typical_counters.charge_regen_mah : 55u));
  }

  assert(!cycleiq_build_counters(NULL, &typical_counters));
  assert(!cycleiq_build_counters(&frame, NULL));
  assert(!cycleiq_read_counters(&frame, NULL));
}

static void test_counters_rejected(void) {
  cycleiq_counters_t before;
  cycleiq_counters_t read;
  memset(&before, 0xAA, sizeof(before));
  memset(&read, 0xAA, sizeof(read));

  for (unsigned page = 0u; page <= UINT8_MAX; page++) {
    cycleiq_counters_t counters = typical_counters;
    cycleiq_frame_t frame = dirty_frame();

    counters.counter = (uint8_t)page;
    assert(cycleiq_build_counters(&frame, &counters) == (page <= 4u));
    if (page > 4u) {
      assert_still_dirty(&frame);
      counters.counter = 0u;
      assert(cycleiq_build_counters(&frame, &counters));
      frame.data[0] = (uint8_t)page;
      assert(!cycleiq_read_counters(&frame, &read));
      assert(memcmp(&read, &before, sizeof(read)) == 0);
      continue;
    }

    /* The boot id is on every page. */
    put_u16(&frame.data[1], 0u);
    assert(!cycleiq_read_counters(&frame, &read));
    assert(memcmp(&read, &before, sizeof(read)) == 0);
    counters.boot_id = 0u;
    frame = dirty_frame();
    assert(!cycleiq_build_counters(&frame, &counters));
    assert_still_dirty(&frame);
  }

  for (unsigned boot_id = 1u; boot_id <= UINT16_MAX; boot_id++) {
    cycleiq_counters_t counters = typical_counters;
    cycleiq_frame_t frame;
    counters.boot_id = (uint16_t)boot_id;
    assert(cycleiq_build_counters(&frame, &counters));
    assert(cycleiq_read_counters(&frame, &read));
    assert(read.boot_id == boot_id);
  }
}

static bool reads_info(const cycleiq_frame_t *frame) {
  cycleiq_info_t info;
  return cycleiq_read_info(frame, &info);
}

/* Bit 8 of the capabilities is unknown in v1: readers pass it through. */
static const cycleiq_info_t typical_info = {
    .proto_major = 1u,
    .proto_minor = 2u,
    .hw_variant = CYCLEIQ_HARDWARE_VARIANT_CYCLEIQ_75_100,
    .boot_id = 0x1234u,
    .param_layout = 0x0107u,
    .app_major = 3u,
    .app_minor = 14u,
    .app_patch = 159u,
    .modes_available =
        (1u << CYCLEIQ_ASSIST_MODE_PAS) | (1u << CYCLEIQ_ASSIST_MODE_TORQUE),
    .gear_count = 5u,
    .capabilities = 0x0100u | CYCLEIQ_CAPABILITY_CONFIG_CHANNEL |
                    CYCLEIQ_CAPABILITY_WHEEL_SPEED_SENSOR,
    .rider_param_id_end = 0x0123u};

static cycleiq_frame_t info_frame(uint8_t page) {
  cycleiq_info_t info = typical_info;
  cycleiq_frame_t frame = dirty_frame();
  info.page = page;
  assert(cycleiq_build_info(&frame, &info));
  return frame;
}

static void assert_info_protocol(const cycleiq_info_t *info) {
  assert(info->proto_major == 1u && info->proto_minor == 2u);
  assert(info->hw_variant == CYCLEIQ_HARDWARE_VARIANT_CYCLEIQ_75_100);
  assert(info->boot_id == 0x1234u && info->param_layout == 0x0107u);
}

static void assert_info_app(const cycleiq_info_t *info) {
  assert(info->app_major == 3u && info->app_minor == 14u);
  assert(info->app_patch == 159u && info->modes_available == 0x03u);
  assert(info->gear_count == 5u && info->capabilities == 0x0141u);
}

static void test_info(void) {
  static const uint8_t pages[3][8] = {
      {0x00, 0x01, 0x02, 0x02, 0x34, 0x12, 0x07, 0x01},
      {0x01, 0x03, 0x0E, 0x9F, 0x03, 0x05, 0x41, 0x01},
      {0x02, 0x23, 0x01},
  };
  cycleiq_frame_t frames[3];
  for (unsigned page = 0u; page < 3u; page++) {
    frames[page] = info_frame((uint8_t)page);
    assert_frame(&frames[page], 0x03C16B16u, pages[page]);
    assert_reads_only(reads_info, &frames[page]);
  }
  memset(&frames[2].data[3], 0xFF, 5u); /* reserved bits */

  /* One struct collects the pages. A repeated page changes only its own. */
  cycleiq_info_t read = {.app_major = 11u,
                         .app_minor = 22u,
                         .app_patch = 33u,
                         .modes_available = 44u,
                         .gear_count = 55u,
                         .capabilities = 66u,
                         .rider_param_id_end = 77u};
  assert(cycleiq_read_info(&frames[0], &read));
  assert(read.page == CYCLEIQ_INFO_PAGE_PROTOCOL);
  assert_info_protocol(&read);
  assert(read.app_major == 11u && read.app_minor == 22u);
  assert(read.app_patch == 33u && read.modes_available == 44u);
  assert(read.gear_count == 55u && read.capabilities == 66u);
  assert(read.rider_param_id_end == 77u);

  assert(cycleiq_read_info(&frames[1], &read));
  assert(read.page == CYCLEIQ_INFO_PAGE_APP);
  assert_info_protocol(&read);
  assert_info_app(&read);
  assert(read.rider_param_id_end == 77u);

  for (unsigned i = 0u; i < 3u; i++) {
    const unsigned page = (i + 2u) % 3u;
    assert(cycleiq_read_info(&frames[page], &read));
    assert(read.page == page);
    assert_info_protocol(&read);
    assert_info_app(&read);
    assert(read.rider_param_id_end == 0x0123u);
  }

  assert(!cycleiq_build_info(NULL, &typical_info));
  assert(!cycleiq_build_info(&frames[0], NULL));
  assert(!cycleiq_read_info(&frames[0], NULL));
}

static void test_info_rejected(void) {
  cycleiq_info_t before;
  cycleiq_info_t read;
  memset(&before, 0xAA, sizeof(before));
  memset(&read, 0xAA, sizeof(read));

  for (unsigned page = 3u; page <= UINT8_MAX; page++) {
    cycleiq_info_t info = typical_info;
    cycleiq_frame_t frame = dirty_frame();
    info.page = (uint8_t)page;
    assert(!cycleiq_build_info(&frame, &info));
    assert_still_dirty(&frame);

    frame = info_frame(CYCLEIQ_INFO_PAGE_PARAMS);
    frame.data[0] = (uint8_t)page;
    assert(!cycleiq_read_info(&frame, &read));
    assert(memcmp(&read, &before, sizeof(read)) == 0);
  }

  cycleiq_info_t no_boot_id = typical_info;
  no_boot_id.boot_id = 0u;
  cycleiq_frame_t frame = dirty_frame();
  assert(!cycleiq_build_info(&frame, &no_boot_id));
  assert_still_dirty(&frame);
  frame = info_frame(CYCLEIQ_INFO_PAGE_PROTOCOL);
  put_u16(&frame.data[4], 0u);
  assert(!cycleiq_read_info(&frame, &read));
  assert(memcmp(&read, &before, sizeof(read)) == 0);

  for (unsigned gears = 0u; gears <= UINT8_MAX; gears++) {
    const bool in_range = gears >= 1u && gears <= 15u;
    cycleiq_info_t info = typical_info;
    info.page = CYCLEIQ_INFO_PAGE_APP;
    info.gear_count = (uint8_t)gears;
    memset(&read, 0xAA, sizeof(read));

    frame = dirty_frame();
    assert(cycleiq_build_info(&frame, &info) == in_range);
    if (!in_range) {
      assert_still_dirty(&frame);
    }
    frame = info_frame(CYCLEIQ_INFO_PAGE_APP);
    frame.data[5] = (uint8_t)gears;
    assert(cycleiq_read_info(&frame, &read) == in_range);
    if (in_range) {
      assert(read.gear_count == gears);
    } else {
      assert(memcmp(&read, &before, sizeof(read)) == 0);
    }
  }
}

/* Values at the ends of the other fields, and what a page doesn't check. */
static void test_info_edges(void) {
  cycleiq_frame_t frame = info_frame(CYCLEIQ_INFO_PAGE_PROTOCOL);
  cycleiq_info_t read = {0};
  memset(&frame.data[1], 0xFF, 7u);
  assert(cycleiq_read_info(&frame, &read));
  assert(read.proto_major == 255u && read.proto_minor == 255u);
  assert(read.hw_variant == 255u);
  assert(read.boot_id == 65535u && read.param_layout == 65535u);

  frame = info_frame(CYCLEIQ_INFO_PAGE_APP);
  memset(&frame.data[1], 0xFF, 7u);
  frame.data[5] = 15u;
  assert(cycleiq_read_info(&frame, &read));
  assert(read.app_major == 255u && read.app_minor == 255u);
  assert(read.app_patch == 255u && read.modes_available == 255u);
  assert(read.gear_count == 15u && read.capabilities == 65535u);

  /* Only the selected page's fields count: the boot id and the gear count
   * are invalid here, but another page's. */
  const cycleiq_info_t params = {.page = CYCLEIQ_INFO_PAGE_PARAMS,
                                 .rider_param_id_end = 65535u};
  const cycleiq_info_t app = {.page = CYCLEIQ_INFO_PAGE_APP, .gear_count = 1u};
  const cycleiq_info_t protocol = {.page = CYCLEIQ_INFO_PAGE_PROTOCOL,
                                   .boot_id = 1u};
  assert(cycleiq_build_info(&frame, &params));
  assert(cycleiq_read_info(&frame, &read));
  assert(read.rider_param_id_end == 65535u);
  assert(cycleiq_build_info(&frame, &app));
  assert(cycleiq_read_info(&frame, &read));
  assert(read.gear_count == 1u);
  assert(cycleiq_build_info(&frame, &protocol));
  assert(cycleiq_read_info(&frame, &read));
  assert(read.boot_id == 1u);
}

static void put_i32(uint8_t *data, int32_t value) {
  const uint32_t bits = (uint32_t)value;
  put_u16(&data[0], bits & 0xFFFFu);
  put_u16(&data[2], bits >> 16);
}

static const int32_t i32_edges[] = {INT32_MIN, -1, 0, 1, INT32_MAX};
#define I32_EDGE_COUNT (sizeof(i32_edges) / sizeof(i32_edges[0]))

static bool reads_config_request(const cycleiq_frame_t *frame) {
  cycleiq_config_request_t request;
  return cycleiq_read_config_request(frame, &request);
}

static const cycleiq_config_request_t typical_config_request = {
    .txn = 5u, .param_id = 0x1234u, .value = -305419896};

static cycleiq_frame_t config_request_frame(cycleiq_config_request_op_t op) {
  cycleiq_config_request_t request = typical_config_request;
  cycleiq_frame_t frame = dirty_frame();
  request.op = op;
  assert(cycleiq_build_config_request(&frame, &request));
  return frame;
}

static void test_config_request(void) {
  /* Only WRITE sends the value. */
  static const uint8_t ops[3][8] = {
      {0x50, 0x34, 0x12},
      {0x51, 0x34, 0x12, 0x88, 0xA9, 0xCB, 0xED},
      {0x52, 0x34, 0x12},
  };
  cycleiq_frame_t frame;

  for (unsigned op = 0u; op < 3u; op++) {
    const bool is_write = op == CYCLEIQ_CONFIG_REQUEST_OP_WRITE;
    cycleiq_config_request_t read = {.value = 77};
    frame = config_request_frame((cycleiq_config_request_op_t)op);
    assert_frame(&frame, 0x04C16A30u, ops[op]);
    assert_reads_only(reads_config_request, &frame);

    memset(&frame.data[is_write ? 7 : 3], 0xFF, is_write ? 1u : 5u);
    assert(cycleiq_read_config_request(&frame, &read)); /* reserved bits */
    assert((unsigned)read.op == op);
    assert(read.txn == 5u && read.param_id == 0x1234u);
    assert(read.value == (is_write ? -305419896 : 77));
  }

  for (size_t i = 0u; i < I32_EDGE_COUNT; i++) {
    const cycleiq_config_request_t request = {
        .op = CYCLEIQ_CONFIG_REQUEST_OP_WRITE,
        .txn = 15u,
        .param_id = 65535u,
        .value = i32_edges[i]};
    uint8_t data[8] = {0xF1, 0xFF, 0xFF};
    cycleiq_config_request_t read;
    put_i32(&data[3], i32_edges[i]);
    frame = dirty_frame();
    assert(cycleiq_build_config_request(&frame, &request));
    assert_frame(&frame, 0x04C16A30u, data);
    assert(cycleiq_read_config_request(&frame, &read));
    assert(read.txn == 15u && read.param_id == 65535u);
    assert(read.value == i32_edges[i]);
  }

  assert(!cycleiq_build_config_request(NULL, &typical_config_request));
  assert(!cycleiq_build_config_request(&frame, NULL));
  assert(!cycleiq_read_config_request(&frame, NULL));
}

static void test_config_request_ranges(void) {
  cycleiq_config_request_t before;
  memset(&before, 0xAA, sizeof(before));

  /* Every op and txn a frame can hold. */
  for (unsigned byte = 0u; byte <= UINT8_MAX; byte++) {
    const unsigned op = byte & 0x0Fu;
    const unsigned txn = byte >> 4;
    const bool valid = op <= 2u && txn >= 1u;
    cycleiq_config_request_t request = typical_config_request;
    cycleiq_config_request_t read;
    cycleiq_frame_t frame = dirty_frame();
    memset(&read, 0xAA, sizeof(read));

    request.op = (cycleiq_config_request_op_t)op;
    request.txn = (uint8_t)txn;
    assert(cycleiq_build_config_request(&frame, &request) == valid);
    if (!valid) {
      assert_still_dirty(&frame);
    }

    frame = config_request_frame(CYCLEIQ_CONFIG_REQUEST_OP_WRITE);
    frame.data[0] = (uint8_t)byte;
    assert(cycleiq_read_config_request(&frame, &read) == valid);
    if (valid) {
      assert((unsigned)read.op == op && read.txn == txn);
    } else {
      assert(memcmp(&read, &before, sizeof(read)) == 0);
    }
  }

  /* Values that would fit after losing their high bits. */
  cycleiq_config_request_t wide_txn = typical_config_request;
  cycleiq_config_request_t wide_op = typical_config_request;
  cycleiq_frame_t frame = dirty_frame();
  wide_txn.txn = 17u;
  wide_op.op = (cycleiq_config_request_op_t)256;
  assert(!cycleiq_build_config_request(&frame, &wide_txn));
  assert(!cycleiq_build_config_request(&frame, &wide_op));
  assert_still_dirty(&frame);
}

static bool reads_config_response(const cycleiq_frame_t *frame) {
  cycleiq_config_response_t response;
  return cycleiq_read_config_response(frame, &response);
}

static const cycleiq_config_response_t typical_config_response = {
    .txn = 3u,
    .param_id = 0x0102u,
    .status = CYCLEIQ_CONFIG_STATUS_BUSY,
    .read_value = 250,
    .write_value = -305419896,
    .kind = CYCLEIQ_CONFIG_KIND_BOOL,
    .decimals = 1u,
    .unit = CYCLEIQ_CONFIG_UNIT_AH,
    .flags = 0x80u | CYCLEIQ_CONFIG_FLAG_STANDSTILL_ONLY,
    .min = -1000,
    .max = 100000};

static cycleiq_frame_t config_response_frame(cycleiq_config_response_op_t op) {
  cycleiq_config_response_t response = typical_config_response;
  cycleiq_frame_t frame = dirty_frame();
  response.op = op;
  assert(cycleiq_build_config_response(&frame, &response));
  return frame;
}

static void test_config_response(void) {
  static const uint8_t ops[5][8] = {
      {0x30, 0x02, 0x01, 0x05, 0xFA, 0x00, 0x00, 0x00},
      {0x31, 0x02, 0x01, 0x05, 0x88, 0xA9, 0xCB, 0xED},
      {0x32, 0x02, 0x01, 0x05, 0x02, 0x01, 0x04, 0x82},
      {0x33, 0x02, 0x01, 0x05, 0x18, 0xFC, 0xFF, 0xFF},
      {0x34, 0x02, 0x01, 0x05, 0xA0, 0x86, 0x01, 0x00},
  };
  const cycleiq_config_response_t others = {.read_value = 11,
                                            .write_value = 22,
                                            .kind = CYCLEIQ_CONFIG_KIND_ENUM,
                                            .decimals = 33u,
                                            .unit = 44u,
                                            .flags = 55u,
                                            .min = 66,
                                            .max = 77};
  cycleiq_frame_t frame;

  for (unsigned op = 0u; op < 5u; op++) {
    cycleiq_config_response_t read = others;
    frame = config_response_frame((cycleiq_config_response_op_t)op);
    assert_frame(&frame, 0x04C16B31u, ops[op]);
    assert_reads_only(reads_config_response, &frame);

    assert(cycleiq_read_config_response(&frame, &read));
    assert((unsigned)read.op == op);
    assert(read.txn == 3u && read.param_id == 0x0102u);
    assert(read.status == CYCLEIQ_CONFIG_STATUS_BUSY);

    /* Only this op's fields are set. */
    const cycleiq_config_response_t *const typical = &typical_config_response;
    const cycleiq_config_response_t *const meta =
        op == CYCLEIQ_CONFIG_RESPONSE_OP_DESC_META ? typical : &others;
    assert(read.read_value == (op == 0u ? typical : &others)->read_value);
    assert(read.write_value == (op == 1u ? typical : &others)->write_value);
    assert(read.kind == meta->kind && read.decimals == meta->decimals);
    assert(read.unit == meta->unit && read.flags == meta->flags);
    assert(read.min == (op == 3u ? typical : &others)->min);
    assert(read.max == (op == 4u ? typical : &others)->max);
  }

  assert(!cycleiq_build_config_response(NULL, &typical_config_response));
  assert(!cycleiq_build_config_response(&frame, NULL));
  assert(!cycleiq_read_config_response(&frame, NULL));
}

static void test_config_response_value_edges(void) {
  for (size_t i = 0u; i < I32_EDGE_COUNT; i++) {
    const int32_t value = i32_edges[i];
    /* kind and decimals are invalid, but not in these ops. */
    cycleiq_config_response_t response = {.param_id = 65535u,
                                          .status = 255u,
                                          .read_value = value,
                                          .write_value = value,
                                          .kind = (cycleiq_config_kind_t)3,
                                          .decimals = 7u,
                                          .min = value,
                                          .max = value};
    uint8_t data[8] = {0x00, 0xFF, 0xFF, 0xFF};
    cycleiq_config_response_t read = {0};
    put_i32(&data[4], value);

    static const cycleiq_config_response_op_t value_ops[] = {
        CYCLEIQ_CONFIG_RESPONSE_OP_READ, CYCLEIQ_CONFIG_RESPONSE_OP_WRITE,
        CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MIN,
        CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MAX};
    for (size_t op = 0u; op < sizeof(value_ops) / sizeof(value_ops[0]); op++) {
      cycleiq_frame_t frame = dirty_frame();
      response.op = value_ops[op];
      data[0] = (uint8_t)value_ops[op];
      assert(cycleiq_build_config_response(&frame, &response));
      assert_frame(&frame, 0x04C16B31u, data);
      assert(cycleiq_read_config_response(&frame, &read));
      assert(read.param_id == 65535u && read.status == 255u);
    }
    assert(read.read_value == value && read.write_value == value);
    assert(read.min == value && read.max == value);
  }
}

static void test_config_response_ranges(void) {
  cycleiq_config_response_t before;
  memset(&before, 0xAA, sizeof(before));

  /* Every op and txn a frame can hold. */
  for (unsigned byte = 0u; byte <= UINT8_MAX; byte++) {
    const unsigned op = byte & 0x0Fu;
    const unsigned txn = byte >> 4;
    const bool valid = op <= 4u;
    cycleiq_config_response_t response = typical_config_response;
    cycleiq_config_response_t read;
    cycleiq_frame_t frame = dirty_frame();
    memset(&read, 0xAA, sizeof(read));

    response.op = (cycleiq_config_response_op_t)op;
    response.txn = (uint8_t)txn;
    assert(cycleiq_build_config_response(&frame, &response) == valid);
    if (!valid) {
      assert_still_dirty(&frame);
    }

    frame = config_response_frame(CYCLEIQ_CONFIG_RESPONSE_OP_DESC_META);
    frame.data[0] = (uint8_t)byte;
    assert(cycleiq_read_config_response(&frame, &read) == valid);
    if (valid) {
      assert((unsigned)read.op == op && read.txn == txn);
    } else {
      assert(memcmp(&read, &before, sizeof(read)) == 0);
    }
  }

  /* kind, decimals, and the open unit and flags, which take every value. */
  for (unsigned value = 0u; value <= UINT8_MAX; value++) {
    const bool in_range[4] = {value <= 2u, value <= 6u, true, true};
    for (unsigned field = 0u; field < 4u; field++) {
      cycleiq_config_response_t response = typical_config_response;
      cycleiq_config_response_t read;
      cycleiq_frame_t frame = dirty_frame();
      memset(&read, 0xAA, sizeof(read));

      response.op = CYCLEIQ_CONFIG_RESPONSE_OP_DESC_META;
      switch (field) {
      case 0u:
        response.kind = (cycleiq_config_kind_t)value;
        break;
      case 1u:
        response.decimals = (uint8_t)value;
        break;
      case 2u:
        response.unit = (uint8_t)value;
        break;
      default:
        response.flags = (uint8_t)value;
        break;
      }
      assert(cycleiq_build_config_response(&frame, &response) ==
             in_range[field]);
      if (!in_range[field]) {
        assert_still_dirty(&frame);
      }

      frame = config_response_frame(CYCLEIQ_CONFIG_RESPONSE_OP_DESC_META);
      frame.data[4u + field] = (uint8_t)value;
      assert(cycleiq_read_config_response(&frame, &read) == in_range[field]);
      if (in_range[field]) {
        assert(read.kind == response.kind);
        assert(read.decimals == response.decimals);
        assert(read.unit == response.unit && read.flags == response.flags);
      } else {
        assert(memcmp(&read, &before, sizeof(read)) == 0);
      }
    }
  }

  /* Values that would fit after losing their high bits. */
  cycleiq_config_response_t wide_txn = typical_config_response;
  cycleiq_config_response_t wide_op = typical_config_response;
  cycleiq_config_response_t wide_kind = typical_config_response;
  cycleiq_frame_t frame = dirty_frame();
  wide_txn.txn = 16u;
  wide_op.op = (cycleiq_config_response_op_t)256;
  wide_kind.op = CYCLEIQ_CONFIG_RESPONSE_OP_DESC_META;
  wide_kind.kind = (cycleiq_config_kind_t)256;
  assert(!cycleiq_build_config_response(&frame, &wide_txn));
  assert(!cycleiq_build_config_response(&frame, &wide_op));
  assert(!cycleiq_build_config_response(&frame, &wide_kind));
  assert_still_dirty(&frame);
}

static bool reads_tuning_log(const cycleiq_frame_t *frame) {
  cycleiq_tuning_log_t log;
  return cycleiq_read_tuning_log(frame, &log);
}

static const cycleiq_tuning_log_t typical_tuning_log = {
    .sample = 9u,
    .cadence_rpm_valid = true,
    .cadence_rpm = 80u,
    .torque_dnm_valid = true,
    .torque_dnm = 450u,
    .speed_ckph_valid = true,
    .speed_ckph = 2530u,
    .flags = 0x80u | CYCLEIQ_TUNING_FLAG_PEDALLING,
    .f_e4 = 7500u,
    .phase_target_da = 623,
    .battery_target_da = -123,
    .phase_cmd_da = -300,
    .limit_scale_e4 = 9876u,
    .bound = CYCLEIQ_TUNING_BOUND_BATTERY_LIMIT,
    .limit_reason = CYCLEIQ_LIMIT_REASON_FET_THERMAL};

static cycleiq_frame_t tuning_log_frame(uint8_t page) {
  cycleiq_tuning_log_t log = typical_tuning_log;
  cycleiq_frame_t frame = dirty_frame();
  log.page = page;
  assert(cycleiq_build_tuning_log(&frame, &log));
  return frame;
}

static void assert_tuning_log_inputs(const cycleiq_tuning_log_t *log) {
  assert(log->cadence_rpm_valid && log->cadence_rpm == 80u);
  assert(log->torque_dnm_valid && log->torque_dnm == 450u);
  assert(log->speed_ckph_valid && log->speed_ckph == 2530u);
  assert(log->flags == 0x81u);
}

static void assert_tuning_log_targets(const cycleiq_tuning_log_t *log) {
  assert(log->f_e4 == 7500u);
  assert(log->phase_target_da == 623 && log->battery_target_da == -123);
}

static void test_tuning_log(void) {
  static const uint8_t pages[3][8] = {
      {0x00, 0x09, 0x50, 0xC2, 0x01, 0xE2, 0x09, 0x81},
      {0x01, 0x09, 0x4C, 0x1D, 0x6F, 0x02, 0x85, 0xFF},
      {0x02, 0x09, 0xD4, 0xFE, 0x94, 0x26, 0x01, 0x04},
  };
  cycleiq_frame_t frames[3];
  for (unsigned page = 0u; page < 3u; page++) {
    frames[page] = tuning_log_frame((uint8_t)page);
    assert_frame(&frames[page], 0x06C16B40u, pages[page]);
    assert_reads_only(reads_tuning_log, &frames[page]);
  }

  /* One struct collects a sample. A repeated page changes only its own. */
  cycleiq_tuning_log_t read = {.f_e4 = 11u,
                               .phase_target_da = 22,
                               .battery_target_da = 33,
                               .phase_cmd_da = 44,
                               .limit_scale_e4 = 55u,
                               .bound = 66u,
                               .limit_reason = 77u};
  assert(cycleiq_read_tuning_log(&frames[0], &read));
  assert(read.page == CYCLEIQ_TUNING_LOG_PAGE_INPUTS && read.sample == 9u);
  assert_tuning_log_inputs(&read);
  assert(read.f_e4 == 11u && read.phase_target_da == 22);
  assert(read.battery_target_da == 33 && read.phase_cmd_da == 44);
  assert(read.limit_scale_e4 == 55u && read.bound == 66u);
  assert(read.limit_reason == 77u);

  assert(cycleiq_read_tuning_log(&frames[1], &read));
  assert(read.page == CYCLEIQ_TUNING_LOG_PAGE_TARGETS && read.sample == 9u);
  assert_tuning_log_inputs(&read);
  assert_tuning_log_targets(&read);
  assert(read.phase_cmd_da == 44 && read.limit_scale_e4 == 55u);
  assert(read.bound == 66u && read.limit_reason == 77u);

  for (unsigned i = 0u; i < 3u; i++) {
    const unsigned page = (i + 2u) % 3u;
    frames[page].data[1] = (uint8_t)(253u + i); /* sample */
    assert(cycleiq_read_tuning_log(&frames[page], &read));
    assert(read.page == page && read.sample == 253u + i);
    assert_tuning_log_inputs(&read);
    assert_tuning_log_targets(&read);
    assert(read.phase_cmd_da == -300 && read.limit_scale_e4 == 9876u);
    assert(read.bound == CYCLEIQ_TUNING_BOUND_BATTERY_LIMIT);
    assert(read.limit_reason == CYCLEIQ_LIMIT_REASON_FET_THERMAL);
  }

  assert(!cycleiq_build_tuning_log(NULL, &typical_tuning_log));
  assert(!cycleiq_build_tuning_log(&frames[0], NULL));
  assert(!cycleiq_read_tuning_log(&frames[0], NULL));
}

static void test_tuning_log_unknown_pages(void) {
  cycleiq_tuning_log_t before;
  cycleiq_tuning_log_t read;
  memset(&before, 0xAA, sizeof(before));
  memset(&read, 0xAA, sizeof(read));

  for (unsigned page = 3u; page <= UINT8_MAX; page++) {
    cycleiq_tuning_log_t log = typical_tuning_log;
    cycleiq_frame_t frame = dirty_frame();
    log.page = (uint8_t)page;
    assert(!cycleiq_build_tuning_log(&frame, &log));
    assert_still_dirty(&frame);

    frame = tuning_log_frame(CYCLEIQ_TUNING_LOG_PAGE_OUTPUT);
    frame.data[0] = (uint8_t)page;
    assert(!cycleiq_read_tuning_log(&frame, &read));
    assert(memcmp(&read, &before, sizeof(read)) == 0);
  }
}

/* The ranges here include the NA value, unlike in the other frames: a builder
 * must not send it for a field that is valid. */
static void test_tuning_log_not_available(void) {
  const cycleiq_tuning_log_t nothing = {.sample = 9u};
  const uint8_t nothing_available[8] = {0x00, 0x09, 0xFF, 0xFF,
                                        0xFF, 0xFF, 0xFF, 0x00};
  cycleiq_frame_t frame = dirty_frame();
  cycleiq_tuning_log_t read = typical_tuning_log;
  assert(cycleiq_build_tuning_log(&frame, &nothing));
  assert_frame(&frame, 0x06C16B40u, nothing_available);
  assert(cycleiq_read_tuning_log(&frame, &read));
  assert(!read.cadence_rpm_valid && read.cadence_rpm == 0u);
  assert(!read.torque_dnm_valid && read.torque_dnm == 0u);
  assert(!read.speed_ckph_valid && read.speed_ckph == 0u);

  /* Whatever is in a field that isn't available, the NA value is sent. */
  const cycleiq_tuning_log_t leftovers = {.sample = 9u,
                                          .cadence_rpm = 255u,
                                          .torque_dnm = 65535u,
                                          .speed_ckph = 65535u,
                                          .f_e4 = 10001u};
  frame = dirty_frame();
  assert(cycleiq_build_tuning_log(&frame, &leftovers));
  assert_frame(&frame, 0x06C16B40u, nothing_available);

  for (unsigned cadence = 0u; cadence <= UINT8_MAX; cadence++) {
    const bool available = cadence != 255u;
    cycleiq_tuning_log_t log = typical_tuning_log;
    log.cadence_rpm = (uint8_t)cadence;
    frame = dirty_frame();
    assert(cycleiq_build_tuning_log(&frame, &log) == available);
    if (!available) {
      assert_still_dirty(&frame);
      continue;
    }
    assert(cycleiq_read_tuning_log(&frame, &read));
    assert(read.cadence_rpm_valid && read.cadence_rpm == cadence);
    assert(read.torque_dnm_valid && read.speed_ckph_valid);
  }

  for (unsigned value = 0u; value <= UINT16_MAX; value++) {
    const bool available = value != 65535u;
    cycleiq_tuning_log_t torque = typical_tuning_log;
    cycleiq_tuning_log_t speed = typical_tuning_log;
    cycleiq_frame_t torque_frame = dirty_frame();
    cycleiq_frame_t speed_frame = dirty_frame();
    torque.torque_dnm = (uint16_t)value;
    speed.speed_ckph = (uint16_t)value;
    assert(cycleiq_build_tuning_log(&torque_frame, &torque) == available);
    assert(cycleiq_build_tuning_log(&speed_frame, &speed) == available);
    if (!available) {
      assert_still_dirty(&torque_frame);
      assert_still_dirty(&speed_frame);
      continue;
    }
    assert(cycleiq_read_tuning_log(&torque_frame, &read));
    assert(read.torque_dnm_valid && read.torque_dnm == value);
    assert(read.cadence_rpm_valid && read.speed_ckph_valid);
    assert(cycleiq_read_tuning_log(&speed_frame, &read));
    assert(read.speed_ckph_valid && read.speed_ckph == value);
    assert(read.cadence_rpm_valid && read.torque_dnm_valid);
  }

  /* On another page those values don't matter. */
  cycleiq_tuning_log_t targets = typical_tuning_log;
  targets.page = CYCLEIQ_TUNING_LOG_PAGE_TARGETS;
  targets.cadence_rpm = 255u;
  targets.limit_scale_e4 = 10001u;
  assert(cycleiq_build_tuning_log(&frame, &targets));
}

static void test_tuning_log_ranges(void) {
  cycleiq_tuning_log_t before;
  memset(&before, 0xAA, sizeof(before));

  /* f and the limiter scale have the same range. */
  for (unsigned value = 0u; value <= UINT16_MAX; value++) {
    const bool in_range = value <= 10000u;
    cycleiq_tuning_log_t f = typical_tuning_log;
    cycleiq_tuning_log_t scale = typical_tuning_log;
    cycleiq_tuning_log_t read;
    cycleiq_frame_t f_frame = dirty_frame();
    cycleiq_frame_t scale_frame = dirty_frame();
    memset(&read, 0xAA, sizeof(read));

    f.page = CYCLEIQ_TUNING_LOG_PAGE_TARGETS;
    f.f_e4 = (uint16_t)value;
    scale.page = CYCLEIQ_TUNING_LOG_PAGE_OUTPUT;
    scale.limit_scale_e4 = (uint16_t)value;
    assert(cycleiq_build_tuning_log(&f_frame, &f) == in_range);
    assert(cycleiq_build_tuning_log(&scale_frame, &scale) == in_range);
    if (!in_range) {
      assert_still_dirty(&f_frame);
      assert_still_dirty(&scale_frame);
    }

    f_frame = tuning_log_frame(CYCLEIQ_TUNING_LOG_PAGE_TARGETS);
    scale_frame = tuning_log_frame(CYCLEIQ_TUNING_LOG_PAGE_OUTPUT);
    put_u16(&f_frame.data[2], value);
    put_u16(&scale_frame.data[4], value);
    if (in_range) {
      assert(cycleiq_read_tuning_log(&f_frame, &read));
      assert(read.f_e4 == value);
      assert(cycleiq_read_tuning_log(&scale_frame, &read));
      assert(read.limit_scale_e4 == value);
    } else {
      assert(!cycleiq_read_tuning_log(&f_frame, &read));
      assert(!cycleiq_read_tuning_log(&scale_frame, &read));
      assert(memcmp(&read, &before, sizeof(read)) == 0);
    }
  }

  /* The other fields take every value: open enums and full-range currents. */
  cycleiq_tuning_log_t extremes = typical_tuning_log;
  cycleiq_tuning_log_t read = {0};
  cycleiq_frame_t frame;
  extremes.phase_target_da = INT16_MIN;
  extremes.battery_target_da = INT16_MAX;
  extremes.phase_cmd_da = INT16_MIN;
  extremes.bound = 255u;
  extremes.limit_reason = 255u;
  extremes.page = CYCLEIQ_TUNING_LOG_PAGE_TARGETS;
  assert(cycleiq_build_tuning_log(&frame, &extremes));
  assert(cycleiq_read_tuning_log(&frame, &read));
  assert(read.phase_target_da == INT16_MIN);
  assert(read.battery_target_da == INT16_MAX);
  extremes.page = CYCLEIQ_TUNING_LOG_PAGE_OUTPUT;
  assert(cycleiq_build_tuning_log(&frame, &extremes));
  assert(cycleiq_read_tuning_log(&frame, &read));
  assert(read.phase_cmd_da == INT16_MIN);
  assert(read.bound == 255u && read.limit_reason == 255u);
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
  test_counters();
  test_counters_rejected();
  test_info();
  test_info_rejected();
  test_info_edges();
  test_config_request();
  test_config_request_ranges();
  test_config_response();
  test_config_response_value_edges();
  test_config_response_ranges();
  test_tuning_log();
  test_tuning_log_unknown_pages();
  test_tuning_log_not_available();
  test_tuning_log_ranges();
  test_ids();
  test_other_ids_are_unknown();
  test_frame_from_can();
  return 0;
}
