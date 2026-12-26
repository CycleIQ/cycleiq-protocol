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

/* The protocol version this library speaks, as sent in heartbeat and info.
 * Devices with different majors don't work together. */
#define CYCLEIQ_PROTOCOL_MAJOR 1u
#define CYCLEIQ_PROTOCOL_MINOR 0u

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

/* Pages of the multiplexed messages. A newer minor version can add pages;
 * readers reject the ones they don't know. */

#define CYCLEIQ_COUNTER_DISTANCE 0u
#define CYCLEIQ_COUNTER_ENERGY_DRAWN 1u
#define CYCLEIQ_COUNTER_ENERGY_REGEN 2u
#define CYCLEIQ_COUNTER_CHARGE_DRAWN 3u
#define CYCLEIQ_COUNTER_CHARGE_REGEN 4u

#define CYCLEIQ_INFO_PAGE_PROTOCOL 0u
#define CYCLEIQ_INFO_PAGE_APP 1u
#define CYCLEIQ_INFO_PAGE_PARAMS 2u

#define CYCLEIQ_TUNING_LOG_PAGE_INPUTS 0u
#define CYCLEIQ_TUNING_LOG_PAGE_TARGETS 1u
#define CYCLEIQ_TUNING_LOG_PAGE_OUTPUT 2u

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
 * reserved bits.
 *
 * A field with a <field>_valid next to it can be "not available" on the wire.
 * If <field>_valid is false, a builder ignores the field and sends the NA
 * value, and a reader has set the field to 0.
 *
 * Counters, info, the config frames and the tuning log send one page per frame;
 * a config frame's page is its op. The struct holds every page's fields: a
 * builder uses only the selected page's, and a reader sets only those of the
 * page it read and leaves the others as they were. */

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

typedef struct {
  cycleiq_config_request_op_t op;
  uint8_t txn; /* 1-15 */
  uint16_t param_id;
  /* CYCLEIQ_CONFIG_REQUEST_OP_WRITE */
  int32_t value; /* in the parameter's own scale */
} cycleiq_config_request_t;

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

bool cycleiq_build_config_request(cycleiq_frame_t *frame,
                                  const cycleiq_config_request_t *request);
bool cycleiq_read_config_request(const cycleiq_frame_t *frame,
                                 cycleiq_config_request_t *request);

/* ESC -> display */

typedef struct {
  uint8_t gear; /* applied, 0-15; 0 = no assist */
  uint8_t mode; /* applied, 0-15; CYCLEIQ_ASSIST_MODE_* */
  cycleiq_ride_mode_t ride_mode;
  bool walk_active; /* walk is driving the motor */
  bool brake;       /* false when no brake input is fitted */
  bool throttle;    /* reserved, always false in v1 */
  cycleiq_power_state_t power_state;
  uint8_t limit_reason; /* CYCLEIQ_LIMIT_REASON_* */
  uint16_t faults;      /* latched; CYCLEIQ_FAULT_* bits */
  uint8_t vesc_fault;   /* VESC's mc_fault_code; 0 = none */
  uint8_t cmd_seq;      /* the last command received; 0 = none since BOOT */
  uint8_t cmd_result;   /* of cmd_seq, 0-15; CYCLEIQ_COMMAND_RESULT_* */
} cycleiq_state_t;

typedef struct {
  bool speed_ckph_valid;
  uint16_t speed_ckph;        /* 0-15000 */
  int16_t power_w;            /* positive when drawing from the battery */
  int16_t battery_current_da; /* positive when drawing from the battery */
  int16_t motor_current_da;   /* phase current */
} cycleiq_live_t;

typedef struct {
  bool cadence_rpm_valid;
  uint8_t cadence_rpm; /* 0-250 */
  bool torque_dnm_valid;
  uint16_t torque_dnm; /* 0-5000 */
  bool rider_power_w_valid;
  uint16_t rider_power_w; /* 0-5000 */
  bool pedalling;
  bool backwards; /* 2-wire PAS only */
} cycleiq_rider_t;

typedef struct {
  bool soc_pct_valid;
  uint8_t soc_pct;     /* 0-100 */
  uint16_t voltage_cv; /* 0-20000 */
} cycleiq_battery_t;

typedef struct {
  bool motor_c_valid;
  int8_t motor_c; /* -40 to 127 */
  bool fet_c_valid;
  int8_t fet_c; /* -40 to 127 */
} cycleiq_thermals_t;

typedef struct {
  uint8_t counter;  /* the page: CYCLEIQ_COUNTER_* */
  uint16_t boot_id; /* 1-65535, on every page */
  /* One per page. They start at 0 at BOOT and only go up. */
  uint32_t distance_m;
  uint32_t energy_drawn_mwh;
  uint32_t energy_regen_mwh;
  uint32_t charge_drawn_mah;
  uint32_t charge_regen_mah;
} cycleiq_counters_t;

typedef struct {
  uint8_t page; /* CYCLEIQ_INFO_PAGE_* */
  /* CYCLEIQ_INFO_PAGE_PROTOCOL */
  uint8_t proto_major;
  uint8_t proto_minor;
  uint8_t hw_variant; /* CYCLEIQ_HARDWARE_VARIANT_* */
  uint16_t boot_id;   /* 1-65535 */
  uint16_t param_layout;
  /* CYCLEIQ_INFO_PAGE_APP */
  uint8_t app_major;
  uint8_t app_minor;
  uint8_t app_patch;
  uint8_t modes_available; /* bit n: CYCLEIQ_ASSIST_MODE_* n */
  uint8_t gear_count;      /* the highest gear, 1-15 */
  uint16_t capabilities;   /* CYCLEIQ_CAPABILITY_* bits */
  /* CYCLEIQ_INFO_PAGE_PARAMS */
  uint16_t rider_param_id_end; /* one past the highest id */
} cycleiq_info_t;

/* Values, min and max are in the parameter's own scale: the shown value is
 * value / 10^decimals. The answer to DESCRIBE is three frames, one per DESC op,
 * or DESC_META alone if the status isn't OK. */
typedef struct {
  cycleiq_config_response_op_t op;
  uint8_t txn; /* the request's, 1-15; 0 = unsolicited */
  uint16_t param_id;
  uint8_t status; /* CYCLEIQ_CONFIG_STATUS_* */
  /* CYCLEIQ_CONFIG_RESPONSE_OP_READ */
  int32_t read_value;
  /* CYCLEIQ_CONFIG_RESPONSE_OP_WRITE */
  int32_t write_value; /* the value now in force */
  /* CYCLEIQ_CONFIG_RESPONSE_OP_DESC_META */
  cycleiq_config_kind_t kind;
  uint8_t decimals; /* 0-6 */
  uint8_t unit;     /* CYCLEIQ_CONFIG_UNIT_* */
  uint8_t flags;    /* CYCLEIQ_CONFIG_FLAG_* bits */
  /* CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MIN */
  int32_t min;
  /* CYCLEIQ_CONFIG_RESPONSE_OP_DESC_MAX */
  int32_t max;
} cycleiq_config_response_t;

/* A sample is three frames, one per page, with the same sample number. */
typedef struct {
  uint8_t page; /* CYCLEIQ_TUNING_LOG_PAGE_* */
  uint8_t sample;
  /* CYCLEIQ_TUNING_LOG_PAGE_INPUTS */
  bool cadence_rpm_valid;
  uint8_t cadence_rpm; /* 0-254 */
  bool torque_dnm_valid;
  uint16_t torque_dnm; /* 0-65534 */
  bool speed_ckph_valid;
  uint16_t speed_ckph; /* 0-65534 */
  uint8_t flags;       /* CYCLEIQ_TUNING_FLAG_* bits */
  /* CYCLEIQ_TUNING_LOG_PAGE_TARGETS */
  uint16_t f_e4; /* 0-10000 */
  int16_t phase_target_da;
  int16_t battery_target_da;
  /* CYCLEIQ_TUNING_LOG_PAGE_OUTPUT */
  int16_t phase_cmd_da;
  uint16_t limit_scale_e4; /* 0-10000 */
  uint8_t bound;           /* CYCLEIQ_TUNING_BOUND_* */
  uint8_t limit_reason;    /* CYCLEIQ_LIMIT_REASON_* */
} cycleiq_tuning_log_t;

bool cycleiq_build_state(cycleiq_frame_t *frame, const cycleiq_state_t *state);
bool cycleiq_read_state(const cycleiq_frame_t *frame, cycleiq_state_t *state);

bool cycleiq_build_live(cycleiq_frame_t *frame, const cycleiq_live_t *live);
bool cycleiq_read_live(const cycleiq_frame_t *frame, cycleiq_live_t *live);

bool cycleiq_build_rider(cycleiq_frame_t *frame, const cycleiq_rider_t *rider);
bool cycleiq_read_rider(const cycleiq_frame_t *frame, cycleiq_rider_t *rider);

bool cycleiq_build_battery(cycleiq_frame_t *frame,
                           const cycleiq_battery_t *battery);
bool cycleiq_read_battery(const cycleiq_frame_t *frame,
                          cycleiq_battery_t *battery);

bool cycleiq_build_thermals(cycleiq_frame_t *frame,
                            const cycleiq_thermals_t *thermals);
bool cycleiq_read_thermals(const cycleiq_frame_t *frame,
                           cycleiq_thermals_t *thermals);

bool cycleiq_build_counters(cycleiq_frame_t *frame,
                            const cycleiq_counters_t *counters);
bool cycleiq_read_counters(const cycleiq_frame_t *frame,
                           cycleiq_counters_t *counters);

bool cycleiq_build_info(cycleiq_frame_t *frame, const cycleiq_info_t *info);
bool cycleiq_read_info(const cycleiq_frame_t *frame, cycleiq_info_t *info);

bool cycleiq_build_config_response(cycleiq_frame_t *frame,
                                   const cycleiq_config_response_t *response);
bool cycleiq_read_config_response(const cycleiq_frame_t *frame,
                                  cycleiq_config_response_t *response);

bool cycleiq_build_tuning_log(cycleiq_frame_t *frame,
                              const cycleiq_tuning_log_t *log);
bool cycleiq_read_tuning_log(const cycleiq_frame_t *frame,
                             cycleiq_tuning_log_t *log);

#ifdef __cplusplus
}
#endif

#endif
