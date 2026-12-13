#ifndef CYCLEIQ_PROTOCOL_H
#define CYCLEIQ_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Classic CAN frames use an extended ID: destination node in bits 8..15 and
 * packet type in bits 0..7. Multi-byte payload values are big-endian. */
#define CYCLEIQ_CAN_MAX_PAYLOAD_LEN 8u
#define CYCLEIQ_DISPLAY_CAN_ID 0x6Au
#define CYCLEIQ_ESC_CAN_ID 0x6Bu

#define CYCLEIQ_CAN_FRAME_ID(node_id, type)                                    \
  (((uint32_t)(node_id) << 8) | (uint8_t)(type))
#define CYCLEIQ_CAN_NODE_ID(can_id) (((can_id) >> 8) & 0xFFu)
#define CYCLEIQ_CAN_PACKET_TYPE(can_id) ((can_id) & 0xFFu)

typedef enum {
  CYCLEIQ_COMMAND_GEAR_UP = 0x01u,
  CYCLEIQ_COMMAND_GEAR_DOWN = 0x02u,
  CYCLEIQ_COMMAND_SET_SUPPORT_MODE = 0x03u,
  CYCLEIQ_COMMAND_SET_RIDE_MODE = 0x04u,
  CYCLEIQ_COMMAND_SET_WALK = 0x05u,
  CYCLEIQ_COMMAND_SYNC_REQUEST = 0x06u,
  CYCLEIQ_COMMAND_SET_CONTROLLER_ENABLED = 0x07u,
} cycleiq_command_t;

typedef enum {
  CYCLEIQ_SUPPORT_MODE_PAS = 0u,
  CYCLEIQ_SUPPORT_MODE_TORQUE = 1u,
} cycleiq_support_mode_t;

typedef enum {
  CYCLEIQ_RIDE_MODE_NORMAL = 0u,
  CYCLEIQ_RIDE_MODE_MOUNTAIN = 1u,
} cycleiq_ride_mode_t;

typedef enum {
  CYCLEIQ_TELEMETRY_STATE = 0x10u,
  CYCLEIQ_TELEMETRY_LIVE = 0x11u,
  CYCLEIQ_TELEMETRY_THERMALS = 0x12u,
  CYCLEIQ_TELEMETRY_BATTERY = 0x13u,
} cycleiq_telemetry_t;

#define CYCLEIQ_COMMAND_EMPTY_LEN 0u
#define CYCLEIQ_COMMAND_SUPPORT_MODE_LEN 1u
#define CYCLEIQ_COMMAND_RIDE_MODE_LEN 1u
#define CYCLEIQ_COMMAND_WALK_LEN 1u
#define CYCLEIQ_COMMAND_CONTROLLER_ENABLED_LEN 1u

#define CYCLEIQ_TELEMETRY_STATE_LEN 5u
#define CYCLEIQ_TELEMETRY_LIVE_LEN 4u
#define CYCLEIQ_TELEMETRY_THERMALS_LEN 2u
#define CYCLEIQ_TELEMETRY_BATTERY_LEN 3u

typedef struct {
  uint32_t id;
  uint8_t len;
  uint8_t data[CYCLEIQ_CAN_MAX_PAYLOAD_LEN];
} cycleiq_frame_t;

void cycleiq_frame_init(cycleiq_frame_t *frame, uint8_t destination_node_id,
                        uint8_t type);
bool cycleiq_frame_from_can(cycleiq_frame_t *frame, uint32_t id,
                            const uint8_t *data, uint8_t len);
bool cycleiq_frame_is_for_node(const cycleiq_frame_t *frame, uint8_t node_id);
uint8_t cycleiq_frame_type(const cycleiq_frame_t *frame);

bool cycleiq_gear_up(cycleiq_frame_t *frame);
bool cycleiq_gear_down(cycleiq_frame_t *frame);
bool cycleiq_set_support_mode(cycleiq_frame_t *frame,
                              cycleiq_support_mode_t mode);
bool cycleiq_set_ride_mode(cycleiq_frame_t *frame, cycleiq_ride_mode_t mode);
bool cycleiq_set_walk(cycleiq_frame_t *frame, bool enabled);
bool cycleiq_sync_request(cycleiq_frame_t *frame);
bool cycleiq_set_controller_enabled(cycleiq_frame_t *frame, bool enabled);

bool cycleiq_read_command_support_mode(const cycleiq_frame_t *frame,
                                       cycleiq_support_mode_t *mode);
bool cycleiq_read_command_ride_mode(const cycleiq_frame_t *frame,
                                    cycleiq_ride_mode_t *mode);
bool cycleiq_read_command_walk(const cycleiq_frame_t *frame, bool *enabled);
bool cycleiq_read_command_controller_enabled(const cycleiq_frame_t *frame,
                                             bool *enabled);

bool cycleiq_telemetry_state(cycleiq_frame_t *frame, uint8_t gear,
                             cycleiq_support_mode_t support_mode,
                             cycleiq_ride_mode_t ride_mode, bool walk_active,
                             bool controller_enabled);
bool cycleiq_telemetry_live(cycleiq_frame_t *frame, uint16_t speed_ckph,
                            int16_t power_w);
bool cycleiq_telemetry_thermals(cycleiq_frame_t *frame, int8_t motor_c,
                                int8_t controller_c);
bool cycleiq_telemetry_battery(cycleiq_frame_t *frame, uint8_t percentage,
                               uint16_t voltage_cv);

bool cycleiq_read_state(const cycleiq_frame_t *frame, uint8_t *gear,
                        cycleiq_support_mode_t *support_mode,
                        cycleiq_ride_mode_t *ride_mode, bool *walk_active,
                        bool *controller_enabled);
bool cycleiq_read_live(const cycleiq_frame_t *frame, uint16_t *speed_ckph,
                       int16_t *power_w);
bool cycleiq_read_thermals(const cycleiq_frame_t *frame, int8_t *motor_c,
                           int8_t *controller_c);
bool cycleiq_read_battery(const cycleiq_frame_t *frame, uint8_t *percentage,
                          uint16_t *voltage_cv);

#ifdef __cplusplus
}
#endif

#endif
