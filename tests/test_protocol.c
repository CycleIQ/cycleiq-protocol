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
  test_ids();
  test_other_ids_are_unknown();
  test_frame_from_can();
  return 0;
}
