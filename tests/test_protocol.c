#include "cycleiq_protocol.h"

#include <assert.h>

static void test_commands(void) {
  cycleiq_frame_t frame;
  cycleiq_support_mode_t support_mode;
  cycleiq_ride_mode_t ride_mode;
  bool walk;
  bool controller_enabled;

  assert(cycleiq_gear_up(&frame));
  assert(frame.id == CYCLEIQ_CAN_FRAME_ID(CYCLEIQ_ESC_CAN_ID,
                                           CYCLEIQ_COMMAND_GEAR_UP));
  assert(frame.len == CYCLEIQ_COMMAND_EMPTY_LEN);
  assert(cycleiq_gear_down(&frame));
  assert(frame.id == CYCLEIQ_CAN_FRAME_ID(CYCLEIQ_ESC_CAN_ID,
                                           CYCLEIQ_COMMAND_GEAR_DOWN));
  assert(frame.len == CYCLEIQ_COMMAND_EMPTY_LEN);
  assert(cycleiq_sync_request(&frame));
  assert(frame.id == CYCLEIQ_CAN_FRAME_ID(CYCLEIQ_ESC_CAN_ID,
                                           CYCLEIQ_COMMAND_SYNC_REQUEST));
  assert(frame.len == CYCLEIQ_COMMAND_EMPTY_LEN);

  assert(cycleiq_set_support_mode(&frame, CYCLEIQ_SUPPORT_MODE_TORQUE));
  assert(cycleiq_read_command_support_mode(&frame, &support_mode));
  assert(support_mode == CYCLEIQ_SUPPORT_MODE_TORQUE);
  assert(!cycleiq_set_support_mode(&frame, (cycleiq_support_mode_t)2));

  assert(cycleiq_set_ride_mode(&frame, CYCLEIQ_RIDE_MODE_MOUNTAIN));
  assert(cycleiq_read_command_ride_mode(&frame, &ride_mode));
  assert(ride_mode == CYCLEIQ_RIDE_MODE_MOUNTAIN);
  assert(!cycleiq_set_ride_mode(&frame, (cycleiq_ride_mode_t)2));

  assert(cycleiq_set_walk(&frame, true));
  assert(cycleiq_read_command_walk(&frame, &walk));
  assert(walk);
  frame.data[0] = 2u;
  assert(!cycleiq_read_command_walk(&frame, &walk));

  assert(cycleiq_set_controller_enabled(&frame, false));
  assert(cycleiq_read_command_controller_enabled(&frame, &controller_enabled));
  assert(!controller_enabled);
  frame.data[0] = 2u;
  assert(!cycleiq_read_command_controller_enabled(&frame,
                                                   &controller_enabled));
}

static void test_telemetry(void) {
  cycleiq_frame_t frame;
  uint8_t gear;
  uint8_t percentage;
  uint16_t speed_ckph;
  uint16_t voltage_cv;
  int16_t power_w;
  int8_t motor_c;
  int8_t controller_c;
  cycleiq_support_mode_t support_mode;
  cycleiq_ride_mode_t ride_mode;
  bool walk;
  bool controller_enabled;

  assert(cycleiq_telemetry_state(&frame, 3u, CYCLEIQ_SUPPORT_MODE_PAS,
                                  CYCLEIQ_RIDE_MODE_NORMAL, true, false));
  assert(cycleiq_read_state(&frame, &gear, &support_mode, &ride_mode, &walk,
                            &controller_enabled));
  assert(gear == 3u && support_mode == CYCLEIQ_SUPPORT_MODE_PAS);
  assert(ride_mode == CYCLEIQ_RIDE_MODE_NORMAL && walk);
  assert(!controller_enabled);
  frame.data[4] = 2u;
  assert(!cycleiq_read_state(&frame, &gear, &support_mode, &ride_mode, &walk,
                             &controller_enabled));

  assert(cycleiq_telemetry_live(&frame, 2534u, -450));
  assert(cycleiq_read_live(&frame, &speed_ckph, &power_w));
  assert(speed_ckph == 2534u && power_w == -450);

  assert(cycleiq_telemetry_thermals(&frame, 67, 52));
  assert(cycleiq_read_thermals(&frame, &motor_c, &controller_c));
  assert(motor_c == 67 && controller_c == 52);

  assert(cycleiq_telemetry_battery(&frame, 95u, 5412u));
  assert(cycleiq_read_battery(&frame, &percentage, &voltage_cv));
  assert(percentage == 95u && voltage_cv == 5412u);
  assert(!cycleiq_telemetry_battery(&frame, 101u, 5412u));
}

static void test_rejects_malformed_frames(void) {
  cycleiq_frame_t frame;
  uint16_t speed_ckph;
  int16_t power_w;

  assert(cycleiq_telemetry_live(&frame, 1u, 1));
  frame.len = CYCLEIQ_TELEMETRY_LIVE_LEN - 1u;
  assert(!cycleiq_read_live(&frame, &speed_ckph, &power_w));
  assert(cycleiq_telemetry_live(&frame, 1u, 1));
  frame.id =
      CYCLEIQ_CAN_FRAME_ID(CYCLEIQ_ESC_CAN_ID, CYCLEIQ_TELEMETRY_LIVE);
  assert(!cycleiq_read_live(&frame, &speed_ckph, &power_w));
}

int main(void) {
  test_commands();
  test_telemetry();
  test_rejects_malformed_frames();
  return 0;
}
