#ifndef CYCLEIQ_PROTOCOL_H
#define CYCLEIQ_PROTOCOL_H

/* CycleIQ protocol v1: frame IDs, enums, and a builder and a reader per
 * message. The frame layout is in docs/protocol.md, the behaviour in
 * docs/spec.md. */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* CAN IDs (29-bit extended). 0xC1 in bits 16..23 marks a CycleIQ frame. */

#define CYCLEIQ_ID(prio, node, msg)                                            \
  (((uint32_t)(prio) << 24) | ((uint32_t)0xC1u << 16) |                        \
   ((uint32_t)(node) << 8) | (uint32_t)(msg))

/* The node that sends the frame. */
#define CYCLEIQ_NODE_DISPLAY 0x6Au
#define CYCLEIQ_NODE_ESC 0x6Bu

/* A lower priority number wins arbitration. */
#define CYCLEIQ_PRIO_CONTROL 0u /* heartbeat, OFF, ride commands, walk */
#define CYCLEIQ_PRIO_STATE 1u
#define CYCLEIQ_PRIO_LIVE 2u
#define CYCLEIQ_PRIO_TELEMETRY 3u /* all other telemetry, and info */
#define CYCLEIQ_PRIO_CONFIG 4u
#define CYCLEIQ_PRIO_TUNING_LOG 6u

/* Message numbers, unique across all nodes. */
typedef enum {
  CYCLEIQ_MSG_UNKNOWN = 0x00u, /* never sent */
  CYCLEIQ_MSG_HEARTBEAT = 0x01u,
  CYCLEIQ_MSG_OFF = 0x02u,
  CYCLEIQ_MSG_COMMAND = 0x03u,
  CYCLEIQ_MSG_WALK = 0x04u,
  CYCLEIQ_MSG_STATE = 0x10u,
  CYCLEIQ_MSG_LIVE = 0x11u,
  CYCLEIQ_MSG_RIDER = 0x12u,
  CYCLEIQ_MSG_BATTERY = 0x13u,
  CYCLEIQ_MSG_THERMALS = 0x14u,
  CYCLEIQ_MSG_COUNTERS = 0x15u,
  CYCLEIQ_MSG_INFO = 0x16u,
  CYCLEIQ_MSG_CONFIG_REQUEST = 0x30u,
  CYCLEIQ_MSG_CONFIG_RESPONSE = 0x31u,
  CYCLEIQ_MSG_TUNING_LOG = 0x40u,
} cycleiq_msg_t;

#define CYCLEIQ_ID_HEARTBEAT                                                   \
  CYCLEIQ_ID(CYCLEIQ_PRIO_CONTROL, CYCLEIQ_NODE_DISPLAY, CYCLEIQ_MSG_HEARTBEAT)
#define CYCLEIQ_ID_OFF                                                         \
  CYCLEIQ_ID(CYCLEIQ_PRIO_CONTROL, CYCLEIQ_NODE_DISPLAY, CYCLEIQ_MSG_OFF)
#define CYCLEIQ_ID_COMMAND                                                     \
  CYCLEIQ_ID(CYCLEIQ_PRIO_CONTROL, CYCLEIQ_NODE_DISPLAY, CYCLEIQ_MSG_COMMAND)
#define CYCLEIQ_ID_WALK                                                        \
  CYCLEIQ_ID(CYCLEIQ_PRIO_CONTROL, CYCLEIQ_NODE_DISPLAY, CYCLEIQ_MSG_WALK)
#define CYCLEIQ_ID_STATE                                                       \
  CYCLEIQ_ID(CYCLEIQ_PRIO_STATE, CYCLEIQ_NODE_ESC, CYCLEIQ_MSG_STATE)
#define CYCLEIQ_ID_LIVE                                                        \
  CYCLEIQ_ID(CYCLEIQ_PRIO_LIVE, CYCLEIQ_NODE_ESC, CYCLEIQ_MSG_LIVE)
#define CYCLEIQ_ID_RIDER                                                       \
  CYCLEIQ_ID(CYCLEIQ_PRIO_TELEMETRY, CYCLEIQ_NODE_ESC, CYCLEIQ_MSG_RIDER)
#define CYCLEIQ_ID_BATTERY                                                     \
  CYCLEIQ_ID(CYCLEIQ_PRIO_TELEMETRY, CYCLEIQ_NODE_ESC, CYCLEIQ_MSG_BATTERY)
#define CYCLEIQ_ID_THERMALS                                                    \
  CYCLEIQ_ID(CYCLEIQ_PRIO_TELEMETRY, CYCLEIQ_NODE_ESC, CYCLEIQ_MSG_THERMALS)
#define CYCLEIQ_ID_COUNTERS                                                    \
  CYCLEIQ_ID(CYCLEIQ_PRIO_TELEMETRY, CYCLEIQ_NODE_ESC, CYCLEIQ_MSG_COUNTERS)
#define CYCLEIQ_ID_INFO                                                        \
  CYCLEIQ_ID(CYCLEIQ_PRIO_TELEMETRY, CYCLEIQ_NODE_ESC, CYCLEIQ_MSG_INFO)
#define CYCLEIQ_ID_CONFIG_REQUEST                                              \
  CYCLEIQ_ID(CYCLEIQ_PRIO_CONFIG, CYCLEIQ_NODE_DISPLAY,                        \
             CYCLEIQ_MSG_CONFIG_REQUEST)
#define CYCLEIQ_ID_CONFIG_RESPONSE                                             \
  CYCLEIQ_ID(CYCLEIQ_PRIO_CONFIG, CYCLEIQ_NODE_ESC, CYCLEIQ_MSG_CONFIG_RESPONSE)
#define CYCLEIQ_ID_TUNING_LOG                                                  \
  CYCLEIQ_ID(CYCLEIQ_PRIO_TUNING_LOG, CYCLEIQ_NODE_ESC, CYCLEIQ_MSG_TUNING_LOG)

/* Open enums: uint8_t fields. A newer minor version can add values, so readers
 * pass unknown ones through. */

#define CYCLEIQ_COMMAND_GEAR_UP 1u
#define CYCLEIQ_COMMAND_GEAR_DOWN 2u
#define CYCLEIQ_COMMAND_SET_MODE 3u      /* arg: an assist mode */
#define CYCLEIQ_COMMAND_SET_RIDE_MODE 4u /* arg: a ride mode */
#define CYCLEIQ_COMMAND_SYNC 5u

#define CYCLEIQ_COMMAND_RESULT_NONE 0u
#define CYCLEIQ_COMMAND_RESULT_APPLIED 1u
#define CYCLEIQ_COMMAND_RESULT_AT_LIMIT 2u
#define CYCLEIQ_COMMAND_RESULT_UNAVAILABLE 3u
#define CYCLEIQ_COMMAND_RESULT_OUTSIDE_WINDOW 4u
#define CYCLEIQ_COMMAND_RESULT_NOT_READY 5u
#define CYCLEIQ_COMMAND_RESULT_INVALID 6u

#define CYCLEIQ_ASSIST_MODE_PAS 0u
#define CYCLEIQ_ASSIST_MODE_TORQUE 1u
#define CYCLEIQ_ASSIST_MODE_HYBRID 2u

#define CYCLEIQ_LIMIT_REASON_NONE 0u
#define CYCLEIQ_LIMIT_REASON_SPEED_LIMIT 1u
#define CYCLEIQ_LIMIT_REASON_BATTERY_LIMIT 2u
#define CYCLEIQ_LIMIT_REASON_MOTOR_THERMAL 3u
#define CYCLEIQ_LIMIT_REASON_FET_THERMAL 4u
#define CYCLEIQ_LIMIT_REASON_LOW_VOLTAGE 5u
#define CYCLEIQ_LIMIT_REASON_STALL 6u
#define CYCLEIQ_LIMIT_REASON_TRACTION 7u
#define CYCLEIQ_LIMIT_REASON_WHEEL_SENSOR_LOST 8u
#define CYCLEIQ_LIMIT_REASON_MOTOR_TEMP_UNKNOWN 9u

#define CYCLEIQ_HARDWARE_VARIANT_UNKNOWN 0u
#define CYCLEIQ_HARDWARE_VARIANT_CYCLEIQ_MINI 1u
#define CYCLEIQ_HARDWARE_VARIANT_CYCLEIQ_75_100 2u

#define CYCLEIQ_OFF_REASON_RIDER 0u
#define CYCLEIQ_OFF_REASON_DISPLAY_AUTO_OFF 1u

#define CYCLEIQ_CONFIG_STATUS_OK 0u
#define CYCLEIQ_CONFIG_STATUS_UNKNOWN_ID 1u
#define CYCLEIQ_CONFIG_STATUS_NOT_WRITABLE 2u
#define CYCLEIQ_CONFIG_STATUS_OUT_OF_RANGE 3u
#define CYCLEIQ_CONFIG_STATUS_NOT_NOW 4u
#define CYCLEIQ_CONFIG_STATUS_BUSY 5u
#define CYCLEIQ_CONFIG_STATUS_STORE_FAILED 6u
#define CYCLEIQ_CONFIG_STATUS_BAD_REQUEST 7u

#define CYCLEIQ_CONFIG_UNIT_NONE 0u
#define CYCLEIQ_CONFIG_UNIT_MM 1u
#define CYCLEIQ_CONFIG_UNIT_KM_H 2u
#define CYCLEIQ_CONFIG_UNIT_A 3u
#define CYCLEIQ_CONFIG_UNIT_AH 4u
#define CYCLEIQ_CONFIG_UNIT_V 5u
#define CYCLEIQ_CONFIG_UNIT_PERCENT 6u
#define CYCLEIQ_CONFIG_UNIT_S 7u
#define CYCLEIQ_CONFIG_UNIT_RPM 8u
#define CYCLEIQ_CONFIG_UNIT_NM 9u
#define CYCLEIQ_CONFIG_UNIT_W 10u

#define CYCLEIQ_TUNING_BOUND_PHASE_TARGET 0u
#define CYCLEIQ_TUNING_BOUND_BATTERY_LIMIT 1u

/* Open bit fields: masks. Readers pass unknown bits through. */

#define CYCLEIQ_FAULT_OUTPUT_NOT_FINITE (1u << 0)
#define CYCLEIQ_FAULT_INPUT_FAULT (1u << 1)
#define CYCLEIQ_FAULT_SENSOR_FAULT (1u << 2)
#define CYCLEIQ_FAULT_STUCK_TORQUE (1u << 3)
#define CYCLEIQ_FAULT_HALL_FAULT (1u << 4)
#define CYCLEIQ_FAULT_VESC_FAULT (1u << 5)

#define CYCLEIQ_CAPABILITY_CONFIG_CHANNEL (1u << 0)
#define CYCLEIQ_CAPABILITY_TUNING_LOG (1u << 1)
#define CYCLEIQ_CAPABILITY_BRAKE_INPUT (1u << 2)
#define CYCLEIQ_CAPABILITY_THROTTLE (1u << 3)
#define CYCLEIQ_CAPABILITY_CADENCE_SENSOR (1u << 4)
#define CYCLEIQ_CAPABILITY_TORQUE_SENSOR (1u << 5)
#define CYCLEIQ_CAPABILITY_WHEEL_SPEED_SENSOR (1u << 6)

#define CYCLEIQ_CONFIG_FLAG_APPLIES_AT_OFF_ON (1u << 0)
#define CYCLEIQ_CONFIG_FLAG_STANDSTILL_ONLY (1u << 1)

#define CYCLEIQ_TUNING_FLAG_PEDALLING (1u << 0)
#define CYCLEIQ_TUNING_FLAG_BRAKE (1u << 1)
#define CYCLEIQ_TUNING_FLAG_WALK_ACTIVE (1u << 2)

/* Closed enums: readers reject any other value. */

typedef enum {
  CYCLEIQ_RIDE_MODE_NORMAL = 0u,
  CYCLEIQ_RIDE_MODE_MOUNTAIN = 1u,
} cycleiq_ride_mode_t;

typedef enum {
  CYCLEIQ_POWER_STATE_BOOT = 0u,
  CYCLEIQ_POWER_STATE_SELFTEST = 1u,
  CYCLEIQ_POWER_STATE_READY = 2u,
  CYCLEIQ_POWER_STATE_HOLD = 3u,
  CYCLEIQ_POWER_STATE_DEGRADED = 4u,
  CYCLEIQ_POWER_STATE_FAULT = 5u,
} cycleiq_power_state_t;

typedef enum {
  CYCLEIQ_CONFIG_REQUEST_OP_READ = 0u,
  CYCLEIQ_CONFIG_REQUEST_OP_WRITE = 1u,
  CYCLEIQ_CONFIG_REQUEST_OP_DESCRIBE = 2u,
} cycleiq_config_request_op_t;

typedef enum {
  CYCLEIQ_CONFIG_RESPONSE_OP_READ = 0u,
  CYCLEIQ_CONFIG_RESPONSE_OP_WRITE = 1u,
  CYCLEIQ_CONFIG_RESPONSE_OP_DESC_META = 2u,
  CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MIN = 3u,
  CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MAX = 4u,
} cycleiq_config_response_op_t;

typedef enum {
  CYCLEIQ_CONFIG_KIND_INTEGER = 0u,
  CYCLEIQ_CONFIG_KIND_ENUM = 1u,
  CYCLEIQ_CONFIG_KIND_BOOL = 2u,
} cycleiq_config_kind_t;

/* Frames */

#define CYCLEIQ_CAN_MAX_PAYLOAD_LEN 8u

typedef struct {
  uint32_t id;
  uint8_t len;
  uint8_t data[CYCLEIQ_CAN_MAX_PAYLOAD_LEN];
} cycleiq_frame_t;

/* Copies a received extended-ID frame. False if len is above 8. Don't pass
 * standard-ID frames: cycleiq_frame_t can't tell them apart. */
bool cycleiq_frame_from_can(cycleiq_frame_t *frame, uint32_t id,
                            const uint8_t *data, uint8_t len);

/* The message with exactly this ID (priority and sender included), or
 * CYCLEIQ_MSG_UNKNOWN. */
cycleiq_msg_t cycleiq_msg_of(uint32_t id);

/* Messages, with the DBC's field names.
 *
 * A builder returns false if a value is out of range, and then leaves the
 * frame untouched. A reader returns false unless the ID, the length and every
 * value are valid, and then leaves the struct untouched. Readers ignore
 * reserved bits. */

/* Display -> ESC */

typedef struct {
  uint8_t proto_major;
  uint8_t proto_minor;
  uint8_t seq;
  uint16_t esc_boot_id; /* the last one seen; 0 = none */
} cycleiq_heartbeat_t;

typedef struct {
  uint8_t reason; /* CYCLEIQ_OFF_REASON_* */
} cycleiq_off_t;

typedef struct {
  uint8_t seq; /* 1-255 */
  uint8_t cmd; /* CYCLEIQ_COMMAND_* */
  uint8_t arg; /* 0 for commands without an argument */
} cycleiq_command_t;

typedef struct {
  uint8_t counter;
} cycleiq_walk_t;

bool cycleiq_build_heartbeat(cycleiq_frame_t *frame,
                             const cycleiq_heartbeat_t *heartbeat);
bool cycleiq_read_heartbeat(const cycleiq_frame_t *frame,
                            cycleiq_heartbeat_t *heartbeat);

bool cycleiq_build_off(cycleiq_frame_t *frame, const cycleiq_off_t *off);
bool cycleiq_read_off(const cycleiq_frame_t *frame, cycleiq_off_t *off);

bool cycleiq_build_command(cycleiq_frame_t *frame,
                           const cycleiq_command_t *command);
bool cycleiq_read_command(const cycleiq_frame_t *frame,
                          cycleiq_command_t *command);

bool cycleiq_build_walk(cycleiq_frame_t *frame, const cycleiq_walk_t *walk);
bool cycleiq_read_walk(const cycleiq_frame_t *frame, cycleiq_walk_t *walk);

#ifdef __cplusplus
}
#endif

#endif
