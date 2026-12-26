/* Generated from vectors/vectors.json by tools/regen.py. Do not edit. */

#include "cycleiq_vectors.h"

#include <stddef.h>
#include <string.h>

#include "cycleiq_protocol.h"

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

static bool same_frame(const cycleiq_frame_t *a, const cycleiq_frame_t *b) {
  return a->id == b->id && a->len == b->len &&
         memcmp(a->data, b->data, sizeof(a->data)) == 0;
}

/* HEARTBEAT */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_heartbeat_t expected;
} heartbeat_vector_t;

static const heartbeat_vector_t heartbeat_vectors[] = {
    {
        .name = "heartbeat_typical",
        .received = {0x00C16A01u, 8u, {0x01, 0x02, 0xC8, 0xEF, 0xBE, 0x00, 0x00, 0x00}},
        .built = {0x00C16A01u, 8u, {0x01, 0x02, 0xC8, 0xEF, 0xBE, 0x00, 0x00, 0x00}},
        .expected = {
            .proto_major = 1u,
            .proto_minor = 2u,
            .seq = 200u,
            .esc_boot_id = 48879u,
        },
    },
    {
        .name = "heartbeat_no_boot_id_seen",
        .received = {0x00C16A01u, 8u, {0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x00C16A01u, 8u, {0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .proto_major = 1u,
            .proto_minor = 0u,
            .seq = 0u,
            .esc_boot_id = 0u,
        },
    },
};

static const char *check_heartbeat(const heartbeat_vector_t *vector) {
  const cycleiq_heartbeat_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_heartbeat_t got;
    memset(&got, fill, sizeof(got));
    if (!cycleiq_read_heartbeat(&vector->received, &got)) {
      return "cycleiq_read_heartbeat() rejects it";
    }
    if (got.proto_major != expected->proto_major) {
      return "cycleiq_read_heartbeat() gets proto_major wrong";
    }
    if (got.proto_minor != expected->proto_minor) {
      return "cycleiq_read_heartbeat() gets proto_minor wrong";
    }
    if (got.seq != expected->seq) {
      return "cycleiq_read_heartbeat() gets seq wrong";
    }
    if (got.esc_boot_id != expected->esc_boot_id) {
      return "cycleiq_read_heartbeat() gets esc_boot_id wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_heartbeat(&built, expected)) {
    return "cycleiq_build_heartbeat() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_heartbeat() builds another frame";
  }
  return NULL;
}

/* OFF */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_off_t expected;
} off_vector_t;

static const off_vector_t off_vectors[] = {
    {
        .name = "off_rider",
        .received = {0x00C16A02u, 8u, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x00C16A02u, 8u, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .reason = 0u,
        },
    },
    {
        .name = "off_display_auto_off",
        .received = {0x00C16A02u, 8u, {0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x00C16A02u, 8u, {0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .reason = 1u,
        },
    },
};

static const char *check_off(const off_vector_t *vector) {
  const cycleiq_off_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_off_t got;
    memset(&got, fill, sizeof(got));
    if (!cycleiq_read_off(&vector->received, &got)) {
      return "cycleiq_read_off() rejects it";
    }
    if (got.reason != expected->reason) {
      return "cycleiq_read_off() gets reason wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_off(&built, expected)) {
    return "cycleiq_build_off() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_off() builds another frame";
  }
  return NULL;
}

/* COMMAND */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_command_t expected;
} command_vector_t;

static const command_vector_t command_vectors[] = {
    {
        .name = "command_set_mode",
        .received = {0x00C16A03u, 8u, {0xFF, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x00C16A03u, 8u, {0xFF, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .seq = 255u,
            .cmd = 3u,
            .arg = 2u,
        },
    },
    {
        .name = "command_unknown_cmd",
        .received = {0x00C16A03u, 8u, {0x01, 0xC8, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x00C16A03u, 8u, {0x01, 0xC8, 0x09, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .seq = 1u,
            .cmd = 200u,
            .arg = 9u,
        },
    },
};

static const char *check_command(const command_vector_t *vector) {
  const cycleiq_command_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_command_t got;
    memset(&got, fill, sizeof(got));
    if (!cycleiq_read_command(&vector->received, &got)) {
      return "cycleiq_read_command() rejects it";
    }
    if (got.seq != expected->seq) {
      return "cycleiq_read_command() gets seq wrong";
    }
    if (got.cmd != expected->cmd) {
      return "cycleiq_read_command() gets cmd wrong";
    }
    if (got.arg != expected->arg) {
      return "cycleiq_read_command() gets arg wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_command(&built, expected)) {
    return "cycleiq_build_command() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_command() builds another frame";
  }
  return NULL;
}

/* WALK */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_walk_t expected;
} walk_vector_t;

static const walk_vector_t walk_vectors[] = {
    {
        .name = "walk_typical",
        .received = {0x00C16A04u, 8u, {0x83, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x00C16A04u, 8u, {0x83, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .counter = 131u,
        },
    },
    {
        .name = "walk_reserved_bits_set",
        .received = {0x00C16A04u, 8u, {0x83, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}},
        .built = {0x00C16A04u, 8u, {0x83, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .counter = 131u,
        },
    },
};

static const char *check_walk(const walk_vector_t *vector) {
  const cycleiq_walk_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_walk_t got;
    memset(&got, fill, sizeof(got));
    if (!cycleiq_read_walk(&vector->received, &got)) {
      return "cycleiq_read_walk() rejects it";
    }
    if (got.counter != expected->counter) {
      return "cycleiq_read_walk() gets counter wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_walk(&built, expected)) {
    return "cycleiq_build_walk() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_walk() builds another frame";
  }
  return NULL;
}

/* CONFIG_REQUEST */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_config_request_t expected;
} config_request_vector_t;

static const config_request_vector_t config_request_vectors[] = {
    {
        .name = "config_request_read",
        .received = {0x04C16A30u, 8u, {0x50, 0x34, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x04C16A30u, 8u, {0x50, 0x34, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .op = 0u,
            .txn = 5u,
            .param_id = 4660u,
        },
    },
    {
        .name = "config_request_read_reserved_bits_set",
        .received = {0x04C16A30u, 8u, {0x50, 0x34, 0x12, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}},
        .built = {0x04C16A30u, 8u, {0x50, 0x34, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .op = 0u,
            .txn = 5u,
            .param_id = 4660u,
        },
    },
    {
        .name = "config_request_write",
        .received = {0x04C16A30u, 8u, {0xF1, 0x02, 0x01, 0x88, 0xA9, 0xCB, 0xED, 0x00}},
        .built = {0x04C16A30u, 8u, {0xF1, 0x02, 0x01, 0x88, 0xA9, 0xCB, 0xED, 0x00}},
        .expected = {
            .op = 1u,
            .txn = 15u,
            .param_id = 258u,
            .value = -305419896,
        },
    },
    {
        .name = "config_request_describe",
        .received = {0x04C16A30u, 8u, {0x12, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x04C16A30u, 8u, {0x12, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .op = 2u,
            .txn = 1u,
            .param_id = 7u,
        },
    },
};

static const char *check_config_request(const config_request_vector_t *vector) {
  const cycleiq_config_request_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_config_request_t got;
    memset(&got, fill, sizeof(got));
    const cycleiq_config_request_t before = got;
    if (!cycleiq_read_config_request(&vector->received, &got)) {
      return "cycleiq_read_config_request() rejects it";
    }
    if (got.op != expected->op) {
      return "cycleiq_read_config_request() gets op wrong";
    }
    if (got.txn != expected->txn) {
      return "cycleiq_read_config_request() gets txn wrong";
    }
    if (got.param_id != expected->param_id) {
      return "cycleiq_read_config_request() gets param_id wrong";
    }
    if (got.value != (expected->op == 1u ? expected->value : before.value)) {
      return "cycleiq_read_config_request() gets value wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_config_request(&built, expected)) {
    return "cycleiq_build_config_request() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_config_request() builds another frame";
  }
  return NULL;
}

/* STATE */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_state_t expected;
} state_vector_t;

static const state_vector_t state_vectors[] = {
    {
        .name = "state_riding",
        .received = {0x01C16B10u, 8u, {0x02, 0x40, 0x00, 0x00, 0x00, 0x00, 0x07, 0x01}},
        .built = {0x01C16B10u, 8u, {0x02, 0x40, 0x00, 0x00, 0x00, 0x00, 0x07, 0x01}},
        .expected = {
            .gear = 2u,
            .mode = 0u,
            .ride_mode = 0u,
            .walk_active = false,
            .brake = false,
            .throttle = false,
            .power_state = 2u,
            .limit_reason = 0u,
            .faults = 0u,
            .vesc_fault = 0u,
            .cmd_seq = 7u,
            .cmd_result = 1u,
        },
    },
    {
        .name = "state_every_field_set",
        .received = {0x01C16B10u, 8u, {0x13, 0x5D, 0x03, 0x22, 0x01, 0x05, 0x2A, 0x02}},
        .built = {0x01C16B10u, 8u, {0x13, 0x5D, 0x03, 0x22, 0x01, 0x05, 0x2A, 0x02}},
        .expected = {
            .gear = 3u,
            .mode = 1u,
            .ride_mode = 1u,
            .walk_active = true,
            .brake = true,
            .throttle = true,
            .power_state = 2u,
            .limit_reason = 3u,
            .faults = 290u,
            .vesc_fault = 5u,
            .cmd_seq = 42u,
            .cmd_result = 2u,
        },
    },
    {
        .name = "state_open_enums_unknown",
        .received = {0x01C16B10u, 8u, {0xFF, 0xA0, 0xC8, 0xFF, 0xFF, 0xFF, 0xFF, 0x0F}},
        .built = {0x01C16B10u, 8u, {0xFF, 0xA0, 0xC8, 0xFF, 0xFF, 0xFF, 0xFF, 0x0F}},
        .expected = {
            .gear = 15u,
            .mode = 15u,
            .ride_mode = 0u,
            .walk_active = false,
            .brake = false,
            .throttle = false,
            .power_state = 5u,
            .limit_reason = 200u,
            .faults = 65535u,
            .vesc_fault = 255u,
            .cmd_seq = 255u,
            .cmd_result = 15u,
        },
    },
    {
        .name = "state_reserved_bits_set",
        .received = {0x01C16B10u, 8u, {0x02, 0x40, 0x00, 0x00, 0x00, 0x00, 0x07, 0xF1}},
        .built = {0x01C16B10u, 8u, {0x02, 0x40, 0x00, 0x00, 0x00, 0x00, 0x07, 0x01}},
        .expected = {
            .gear = 2u,
            .mode = 0u,
            .ride_mode = 0u,
            .walk_active = false,
            .brake = false,
            .throttle = false,
            .power_state = 2u,
            .limit_reason = 0u,
            .faults = 0u,
            .vesc_fault = 0u,
            .cmd_seq = 7u,
            .cmd_result = 1u,
        },
    },
};

static const char *check_state(const state_vector_t *vector) {
  const cycleiq_state_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_state_t got;
    memset(&got, fill, sizeof(got));
    if (!cycleiq_read_state(&vector->received, &got)) {
      return "cycleiq_read_state() rejects it";
    }
    if (got.gear != expected->gear) {
      return "cycleiq_read_state() gets gear wrong";
    }
    if (got.mode != expected->mode) {
      return "cycleiq_read_state() gets mode wrong";
    }
    if (got.ride_mode != expected->ride_mode) {
      return "cycleiq_read_state() gets ride_mode wrong";
    }
    if (got.walk_active != expected->walk_active) {
      return "cycleiq_read_state() gets walk_active wrong";
    }
    if (got.brake != expected->brake) {
      return "cycleiq_read_state() gets brake wrong";
    }
    if (got.throttle != expected->throttle) {
      return "cycleiq_read_state() gets throttle wrong";
    }
    if (got.power_state != expected->power_state) {
      return "cycleiq_read_state() gets power_state wrong";
    }
    if (got.limit_reason != expected->limit_reason) {
      return "cycleiq_read_state() gets limit_reason wrong";
    }
    if (got.faults != expected->faults) {
      return "cycleiq_read_state() gets faults wrong";
    }
    if (got.vesc_fault != expected->vesc_fault) {
      return "cycleiq_read_state() gets vesc_fault wrong";
    }
    if (got.cmd_seq != expected->cmd_seq) {
      return "cycleiq_read_state() gets cmd_seq wrong";
    }
    if (got.cmd_result != expected->cmd_result) {
      return "cycleiq_read_state() gets cmd_result wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_state(&built, expected)) {
    return "cycleiq_build_state() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_state() builds another frame";
  }
  return NULL;
}

/* LIVE */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_live_t expected;
} live_vector_t;

static const live_vector_t live_vectors[] = {
    {
        .name = "live_typical",
        .received = {0x02C16B11u, 8u, {0xE2, 0x09, 0x2C, 0x01, 0x7B, 0x00, 0xC8, 0x00}},
        .built = {0x02C16B11u, 8u, {0xE2, 0x09, 0x2C, 0x01, 0x7B, 0x00, 0xC8, 0x00}},
        .expected = {
            .speed_ckph_valid = true,
            .speed_ckph = 2530u,
            .power_w = 300,
            .battery_current_da = 123,
            .motor_current_da = 200,
        },
    },
    {
        .name = "live_negative",
        .received = {0x02C16B11u, 8u, {0x98, 0x3A, 0xD4, 0xFE, 0x85, 0xFF, 0x00, 0x80}},
        .built = {0x02C16B11u, 8u, {0x98, 0x3A, 0xD4, 0xFE, 0x85, 0xFF, 0x00, 0x80}},
        .expected = {
            .speed_ckph_valid = true,
            .speed_ckph = 15000u,
            .power_w = -300,
            .battery_current_da = -123,
            .motor_current_da = -32768,
        },
    },
    {
        .name = "live_speed_na",
        .received = {0x02C16B11u, 8u, {0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x02C16B11u, 8u, {0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .speed_ckph_valid = false,
            .speed_ckph = 0u,
            .power_w = 0,
            .battery_current_da = 0,
            .motor_current_da = 0,
        },
    },
};

static const char *check_live(const live_vector_t *vector) {
  const cycleiq_live_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_live_t got;
    memset(&got, fill, sizeof(got));
    if (!cycleiq_read_live(&vector->received, &got)) {
      return "cycleiq_read_live() rejects it";
    }
    if (got.speed_ckph_valid != expected->speed_ckph_valid) {
      return "cycleiq_read_live() gets speed_ckph_valid wrong";
    }
    if (got.speed_ckph != expected->speed_ckph) {
      return "cycleiq_read_live() gets speed_ckph wrong";
    }
    if (got.power_w != expected->power_w) {
      return "cycleiq_read_live() gets power_w wrong";
    }
    if (got.battery_current_da != expected->battery_current_da) {
      return "cycleiq_read_live() gets battery_current_da wrong";
    }
    if (got.motor_current_da != expected->motor_current_da) {
      return "cycleiq_read_live() gets motor_current_da wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_live(&built, expected)) {
    return "cycleiq_build_live() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_live() builds another frame";
  }
  return NULL;
}

/* RIDER */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_rider_t expected;
} rider_vector_t;

static const rider_vector_t rider_vectors[] = {
    {
        .name = "rider_typical",
        .received = {0x03C16B12u, 8u, {0x50, 0xC2, 0x01, 0x7A, 0x01, 0x03, 0x00, 0x00}},
        .built = {0x03C16B12u, 8u, {0x50, 0xC2, 0x01, 0x7A, 0x01, 0x03, 0x00, 0x00}},
        .expected = {
            .cadence_rpm_valid = true,
            .cadence_rpm = 80u,
            .torque_dnm_valid = true,
            .torque_dnm = 450u,
            .rider_power_w_valid = true,
            .rider_power_w = 378u,
            .pedalling = true,
            .backwards = true,
        },
    },
    {
        .name = "rider_all_na",
        .received = {0x03C16B12u, 8u, {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00}},
        .built = {0x03C16B12u, 8u, {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00}},
        .expected = {
            .cadence_rpm_valid = false,
            .cadence_rpm = 0u,
            .torque_dnm_valid = false,
            .torque_dnm = 0u,
            .rider_power_w_valid = false,
            .rider_power_w = 0u,
            .pedalling = false,
            .backwards = false,
        },
    },
    {
        .name = "rider_no_torque_sensor",
        .received = {0x03C16B12u, 8u, {0x50, 0xFF, 0xFF, 0xFF, 0xFF, 0x01, 0x00, 0x00}},
        .built = {0x03C16B12u, 8u, {0x50, 0xFF, 0xFF, 0xFF, 0xFF, 0x01, 0x00, 0x00}},
        .expected = {
            .cadence_rpm_valid = true,
            .cadence_rpm = 80u,
            .torque_dnm_valid = false,
            .torque_dnm = 0u,
            .rider_power_w_valid = false,
            .rider_power_w = 0u,
            .pedalling = true,
            .backwards = false,
        },
    },
};

static const char *check_rider(const rider_vector_t *vector) {
  const cycleiq_rider_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_rider_t got;
    memset(&got, fill, sizeof(got));
    if (!cycleiq_read_rider(&vector->received, &got)) {
      return "cycleiq_read_rider() rejects it";
    }
    if (got.cadence_rpm_valid != expected->cadence_rpm_valid) {
      return "cycleiq_read_rider() gets cadence_rpm_valid wrong";
    }
    if (got.cadence_rpm != expected->cadence_rpm) {
      return "cycleiq_read_rider() gets cadence_rpm wrong";
    }
    if (got.torque_dnm_valid != expected->torque_dnm_valid) {
      return "cycleiq_read_rider() gets torque_dnm_valid wrong";
    }
    if (got.torque_dnm != expected->torque_dnm) {
      return "cycleiq_read_rider() gets torque_dnm wrong";
    }
    if (got.rider_power_w_valid != expected->rider_power_w_valid) {
      return "cycleiq_read_rider() gets rider_power_w_valid wrong";
    }
    if (got.rider_power_w != expected->rider_power_w) {
      return "cycleiq_read_rider() gets rider_power_w wrong";
    }
    if (got.pedalling != expected->pedalling) {
      return "cycleiq_read_rider() gets pedalling wrong";
    }
    if (got.backwards != expected->backwards) {
      return "cycleiq_read_rider() gets backwards wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_rider(&built, expected)) {
    return "cycleiq_build_rider() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_rider() builds another frame";
  }
  return NULL;
}

/* BATTERY */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_battery_t expected;
} battery_vector_t;

static const battery_vector_t battery_vectors[] = {
    {
        .name = "battery_typical",
        .received = {0x03C16B13u, 8u, {0x57, 0x72, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x03C16B13u, 8u, {0x57, 0x72, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .soc_pct_valid = true,
            .soc_pct = 87u,
            .voltage_cv = 5234u,
        },
    },
    {
        .name = "battery_soc_na",
        .received = {0x03C16B13u, 8u, {0xFF, 0x72, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x03C16B13u, 8u, {0xFF, 0x72, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .soc_pct_valid = false,
            .soc_pct = 0u,
            .voltage_cv = 5234u,
        },
    },
};

static const char *check_battery(const battery_vector_t *vector) {
  const cycleiq_battery_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_battery_t got;
    memset(&got, fill, sizeof(got));
    if (!cycleiq_read_battery(&vector->received, &got)) {
      return "cycleiq_read_battery() rejects it";
    }
    if (got.soc_pct_valid != expected->soc_pct_valid) {
      return "cycleiq_read_battery() gets soc_pct_valid wrong";
    }
    if (got.soc_pct != expected->soc_pct) {
      return "cycleiq_read_battery() gets soc_pct wrong";
    }
    if (got.voltage_cv != expected->voltage_cv) {
      return "cycleiq_read_battery() gets voltage_cv wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_battery(&built, expected)) {
    return "cycleiq_build_battery() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_battery() builds another frame";
  }
  return NULL;
}

/* THERMALS */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_thermals_t expected;
} thermals_vector_t;

static const thermals_vector_t thermals_vectors[] = {
    {
        .name = "thermals_typical",
        .received = {0x03C16B14u, 8u, {0x55, 0xFB, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x03C16B14u, 8u, {0x55, 0xFB, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .motor_c_valid = true,
            .motor_c = 85,
            .fet_c_valid = true,
            .fet_c = -5,
        },
    },
    {
        .name = "thermals_range_ends",
        .received = {0x03C16B14u, 8u, {0xD8, 0x7F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x03C16B14u, 8u, {0xD8, 0x7F, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .motor_c_valid = true,
            .motor_c = -40,
            .fet_c_valid = true,
            .fet_c = 127,
        },
    },
    {
        .name = "thermals_motor_na",
        .received = {0x03C16B14u, 8u, {0x80, 0x1E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x03C16B14u, 8u, {0x80, 0x1E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .motor_c_valid = false,
            .motor_c = 0,
            .fet_c_valid = true,
            .fet_c = 30,
        },
    },
    {
        .name = "thermals_fet_na",
        .received = {0x03C16B14u, 8u, {0x1E, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x03C16B14u, 8u, {0x1E, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .motor_c_valid = true,
            .motor_c = 30,
            .fet_c_valid = false,
            .fet_c = 0,
        },
    },
};

static const char *check_thermals(const thermals_vector_t *vector) {
  const cycleiq_thermals_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_thermals_t got;
    memset(&got, fill, sizeof(got));
    if (!cycleiq_read_thermals(&vector->received, &got)) {
      return "cycleiq_read_thermals() rejects it";
    }
    if (got.motor_c_valid != expected->motor_c_valid) {
      return "cycleiq_read_thermals() gets motor_c_valid wrong";
    }
    if (got.motor_c != expected->motor_c) {
      return "cycleiq_read_thermals() gets motor_c wrong";
    }
    if (got.fet_c_valid != expected->fet_c_valid) {
      return "cycleiq_read_thermals() gets fet_c_valid wrong";
    }
    if (got.fet_c != expected->fet_c) {
      return "cycleiq_read_thermals() gets fet_c wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_thermals(&built, expected)) {
    return "cycleiq_build_thermals() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_thermals() builds another frame";
  }
  return NULL;
}

/* COUNTERS */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_counters_t expected;
} counters_vector_t;

static const counters_vector_t counters_vectors[] = {
    {
        .name = "counters_distance",
        .received = {0x03C16B15u, 8u, {0x00, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12, 0x00}},
        .built = {0x03C16B15u, 8u, {0x00, 0x34, 0x12, 0x78, 0x56, 0x34, 0x12, 0x00}},
        .expected = {
            .counter = 0u,
            .boot_id = 4660u,
            .distance_m = 305419896u,
        },
    },
    {
        .name = "counters_energy_drawn",
        .received = {0x03C16B15u, 8u, {0x01, 0x34, 0x12, 0xEF, 0xCD, 0xAB, 0x89, 0x00}},
        .built = {0x03C16B15u, 8u, {0x01, 0x34, 0x12, 0xEF, 0xCD, 0xAB, 0x89, 0x00}},
        .expected = {
            .counter = 1u,
            .boot_id = 4660u,
            .energy_drawn_mwh = 2309737967u,
        },
    },
    {
        .name = "counters_energy_regen",
        .received = {0x03C16B15u, 8u, {0x02, 0x34, 0x12, 0x87, 0xD6, 0x12, 0x00, 0x00}},
        .built = {0x03C16B15u, 8u, {0x02, 0x34, 0x12, 0x87, 0xD6, 0x12, 0x00, 0x00}},
        .expected = {
            .counter = 2u,
            .boot_id = 4660u,
            .energy_regen_mwh = 1234567u,
        },
    },
    {
        .name = "counters_charge_drawn",
        .received = {0x03C16B15u, 8u, {0x03, 0x34, 0x12, 0x31, 0xD4, 0x00, 0x00, 0x00}},
        .built = {0x03C16B15u, 8u, {0x03, 0x34, 0x12, 0x31, 0xD4, 0x00, 0x00, 0x00}},
        .expected = {
            .counter = 3u,
            .boot_id = 4660u,
            .charge_drawn_mah = 54321u,
        },
    },
    {
        .name = "counters_charge_regen",
        .received = {0x03C16B15u, 8u, {0x04, 0x34, 0x12, 0xFF, 0xFF, 0xFF, 0xFF, 0x00}},
        .built = {0x03C16B15u, 8u, {0x04, 0x34, 0x12, 0xFF, 0xFF, 0xFF, 0xFF, 0x00}},
        .expected = {
            .counter = 4u,
            .boot_id = 4660u,
            .charge_regen_mah = 4294967295u,
        },
    },
};

static const char *check_counters(const counters_vector_t *vector) {
  const cycleiq_counters_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_counters_t got;
    memset(&got, fill, sizeof(got));
    const cycleiq_counters_t before = got;
    if (!cycleiq_read_counters(&vector->received, &got)) {
      return "cycleiq_read_counters() rejects it";
    }
    if (got.counter != expected->counter) {
      return "cycleiq_read_counters() gets counter wrong";
    }
    if (got.boot_id != expected->boot_id) {
      return "cycleiq_read_counters() gets boot_id wrong";
    }
    if (got.distance_m != (expected->counter == 0u ? expected->distance_m : before.distance_m)) {
      return "cycleiq_read_counters() gets distance_m wrong";
    }
    if (got.energy_drawn_mwh != (expected->counter == 1u ? expected->energy_drawn_mwh : before.energy_drawn_mwh)) {
      return "cycleiq_read_counters() gets energy_drawn_mwh wrong";
    }
    if (got.energy_regen_mwh != (expected->counter == 2u ? expected->energy_regen_mwh : before.energy_regen_mwh)) {
      return "cycleiq_read_counters() gets energy_regen_mwh wrong";
    }
    if (got.charge_drawn_mah != (expected->counter == 3u ? expected->charge_drawn_mah : before.charge_drawn_mah)) {
      return "cycleiq_read_counters() gets charge_drawn_mah wrong";
    }
    if (got.charge_regen_mah != (expected->counter == 4u ? expected->charge_regen_mah : before.charge_regen_mah)) {
      return "cycleiq_read_counters() gets charge_regen_mah wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_counters(&built, expected)) {
    return "cycleiq_build_counters() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_counters() builds another frame";
  }
  return NULL;
}

/* INFO */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_info_t expected;
} info_vector_t;

static const info_vector_t info_vectors[] = {
    {
        .name = "info_protocol",
        .received = {0x03C16B16u, 8u, {0x00, 0x01, 0x02, 0x02, 0x34, 0x12, 0x07, 0x01}},
        .built = {0x03C16B16u, 8u, {0x00, 0x01, 0x02, 0x02, 0x34, 0x12, 0x07, 0x01}},
        .expected = {
            .page = 0u,
            .proto_major = 1u,
            .proto_minor = 2u,
            .hw_variant = 2u,
            .boot_id = 4660u,
            .param_layout = 263u,
        },
    },
    {
        .name = "info_app",
        .received = {0x03C16B16u, 8u, {0x01, 0x03, 0x0E, 0x9F, 0x03, 0x05, 0x75, 0x01}},
        .built = {0x03C16B16u, 8u, {0x01, 0x03, 0x0E, 0x9F, 0x03, 0x05, 0x75, 0x01}},
        .expected = {
            .page = 1u,
            .app_major = 3u,
            .app_minor = 14u,
            .app_patch = 159u,
            .modes_available = 3u,
            .gear_count = 5u,
            .capabilities = 373u,
        },
    },
    {
        .name = "info_params",
        .received = {0x03C16B16u, 8u, {0x02, 0x23, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .built = {0x03C16B16u, 8u, {0x02, 0x23, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00}},
        .expected = {
            .page = 2u,
            .rider_param_id_end = 291u,
        },
    },
};

static const char *check_info(const info_vector_t *vector) {
  const cycleiq_info_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_info_t got;
    memset(&got, fill, sizeof(got));
    const cycleiq_info_t before = got;
    if (!cycleiq_read_info(&vector->received, &got)) {
      return "cycleiq_read_info() rejects it";
    }
    if (got.page != expected->page) {
      return "cycleiq_read_info() gets page wrong";
    }
    if (got.proto_major != (expected->page == 0u ? expected->proto_major : before.proto_major)) {
      return "cycleiq_read_info() gets proto_major wrong";
    }
    if (got.app_major != (expected->page == 1u ? expected->app_major : before.app_major)) {
      return "cycleiq_read_info() gets app_major wrong";
    }
    if (got.rider_param_id_end != (expected->page == 2u ? expected->rider_param_id_end : before.rider_param_id_end)) {
      return "cycleiq_read_info() gets rider_param_id_end wrong";
    }
    if (got.proto_minor != (expected->page == 0u ? expected->proto_minor : before.proto_minor)) {
      return "cycleiq_read_info() gets proto_minor wrong";
    }
    if (got.app_minor != (expected->page == 1u ? expected->app_minor : before.app_minor)) {
      return "cycleiq_read_info() gets app_minor wrong";
    }
    if (got.hw_variant != (expected->page == 0u ? expected->hw_variant : before.hw_variant)) {
      return "cycleiq_read_info() gets hw_variant wrong";
    }
    if (got.app_patch != (expected->page == 1u ? expected->app_patch : before.app_patch)) {
      return "cycleiq_read_info() gets app_patch wrong";
    }
    if (got.boot_id != (expected->page == 0u ? expected->boot_id : before.boot_id)) {
      return "cycleiq_read_info() gets boot_id wrong";
    }
    if (got.modes_available != (expected->page == 1u ? expected->modes_available : before.modes_available)) {
      return "cycleiq_read_info() gets modes_available wrong";
    }
    if (got.gear_count != (expected->page == 1u ? expected->gear_count : before.gear_count)) {
      return "cycleiq_read_info() gets gear_count wrong";
    }
    if (got.param_layout != (expected->page == 0u ? expected->param_layout : before.param_layout)) {
      return "cycleiq_read_info() gets param_layout wrong";
    }
    if (got.capabilities != (expected->page == 1u ? expected->capabilities : before.capabilities)) {
      return "cycleiq_read_info() gets capabilities wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_info(&built, expected)) {
    return "cycleiq_build_info() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_info() builds another frame";
  }
  return NULL;
}

/* CONFIG_RESPONSE */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_config_response_t expected;
} config_response_vector_t;

static const config_response_vector_t config_response_vectors[] = {
    {
        .name = "config_response_read_ok",
        .received = {0x04C16B31u, 8u, {0x10, 0x02, 0x01, 0x00, 0xFA, 0x00, 0x00, 0x00}},
        .built = {0x04C16B31u, 8u, {0x10, 0x02, 0x01, 0x00, 0xFA, 0x00, 0x00, 0x00}},
        .expected = {
            .op = 0u,
            .txn = 1u,
            .param_id = 258u,
            .status = 0u,
            .read_value = 250,
        },
    },
    {
        .name = "config_response_read_busy",
        .received = {0x04C16B31u, 8u, {0x50, 0x02, 0x01, 0x05, 0x88, 0xA9, 0xCB, 0xED}},
        .built = {0x04C16B31u, 8u, {0x50, 0x02, 0x01, 0x05, 0x88, 0xA9, 0xCB, 0xED}},
        .expected = {
            .op = 0u,
            .txn = 5u,
            .param_id = 258u,
            .status = 5u,
            .read_value = -305419896,
        },
    },
    {
        .name = "config_response_write_not_now",
        .received = {0x04C16B31u, 8u, {0xF1, 0x02, 0x01, 0x04, 0x78, 0x56, 0x34, 0x12}},
        .built = {0x04C16B31u, 8u, {0xF1, 0x02, 0x01, 0x04, 0x78, 0x56, 0x34, 0x12}},
        .expected = {
            .op = 1u,
            .txn = 15u,
            .param_id = 258u,
            .status = 4u,
            .write_value = 305419896,
        },
    },
    {
        .name = "config_response_store_failed_unsolicited",
        .received = {0x04C16B31u, 8u, {0x01, 0x02, 0x01, 0x06, 0x19, 0x00, 0x00, 0x00}},
        .built = {0x04C16B31u, 8u, {0x01, 0x02, 0x01, 0x06, 0x19, 0x00, 0x00, 0x00}},
        .expected = {
            .op = 1u,
            .txn = 0u,
            .param_id = 258u,
            .status = 6u,
            .write_value = 25,
        },
    },
    {
        .name = "config_response_desc_meta",
        .received = {0x04C16B31u, 8u, {0x32, 0x02, 0x01, 0x09, 0x02, 0x01, 0x04, 0x03}},
        .built = {0x04C16B31u, 8u, {0x32, 0x02, 0x01, 0x09, 0x02, 0x01, 0x04, 0x03}},
        .expected = {
            .op = 2u,
            .txn = 3u,
            .param_id = 258u,
            .status = 9u,
            .kind = 2u,
            .decimals = 1u,
            .unit = 4u,
            .flags = 3u,
        },
    },
    {
        .name = "config_response_desc_min",
        .received = {0x04C16B31u, 8u, {0x33, 0x02, 0x01, 0x07, 0x18, 0xFC, 0xFF, 0xFF}},
        .built = {0x04C16B31u, 8u, {0x33, 0x02, 0x01, 0x07, 0x18, 0xFC, 0xFF, 0xFF}},
        .expected = {
            .op = 3u,
            .txn = 3u,
            .param_id = 258u,
            .status = 7u,
            .min = -1000,
        },
    },
    {
        .name = "config_response_desc_max",
        .received = {0x04C16B31u, 8u, {0x34, 0x02, 0x01, 0x07, 0xA0, 0x86, 0x01, 0x00}},
        .built = {0x04C16B31u, 8u, {0x34, 0x02, 0x01, 0x07, 0xA0, 0x86, 0x01, 0x00}},
        .expected = {
            .op = 4u,
            .txn = 3u,
            .param_id = 258u,
            .status = 7u,
            .max = 100000,
        },
    },
};

static const char *check_config_response(const config_response_vector_t *vector) {
  const cycleiq_config_response_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_config_response_t got;
    memset(&got, fill, sizeof(got));
    const cycleiq_config_response_t before = got;
    if (!cycleiq_read_config_response(&vector->received, &got)) {
      return "cycleiq_read_config_response() rejects it";
    }
    if (got.op != expected->op) {
      return "cycleiq_read_config_response() gets op wrong";
    }
    if (got.txn != expected->txn) {
      return "cycleiq_read_config_response() gets txn wrong";
    }
    if (got.param_id != expected->param_id) {
      return "cycleiq_read_config_response() gets param_id wrong";
    }
    if (got.status != expected->status) {
      return "cycleiq_read_config_response() gets status wrong";
    }
    if (got.read_value != (expected->op == 0u ? expected->read_value : before.read_value)) {
      return "cycleiq_read_config_response() gets read_value wrong";
    }
    if (got.write_value != (expected->op == 1u ? expected->write_value : before.write_value)) {
      return "cycleiq_read_config_response() gets write_value wrong";
    }
    if (got.kind != (expected->op == 2u ? expected->kind : before.kind)) {
      return "cycleiq_read_config_response() gets kind wrong";
    }
    if (got.min != (expected->op == 3u ? expected->min : before.min)) {
      return "cycleiq_read_config_response() gets min wrong";
    }
    if (got.max != (expected->op == 4u ? expected->max : before.max)) {
      return "cycleiq_read_config_response() gets max wrong";
    }
    if (got.decimals != (expected->op == 2u ? expected->decimals : before.decimals)) {
      return "cycleiq_read_config_response() gets decimals wrong";
    }
    if (got.unit != (expected->op == 2u ? expected->unit : before.unit)) {
      return "cycleiq_read_config_response() gets unit wrong";
    }
    if (got.flags != (expected->op == 2u ? expected->flags : before.flags)) {
      return "cycleiq_read_config_response() gets flags wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_config_response(&built, expected)) {
    return "cycleiq_build_config_response() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_config_response() builds another frame";
  }
  return NULL;
}

/* TUNING_LOG */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
  cycleiq_frame_t built; /* received, with its reserved bits 0 */
  cycleiq_tuning_log_t expected;
} tuning_log_vector_t;

static const tuning_log_vector_t tuning_log_vectors[] = {
    {
        .name = "tuning_log_inputs",
        .received = {0x06C16B40u, 8u, {0x00, 0x09, 0x50, 0xC2, 0x01, 0xE2, 0x09, 0x05}},
        .built = {0x06C16B40u, 8u, {0x00, 0x09, 0x50, 0xC2, 0x01, 0xE2, 0x09, 0x05}},
        .expected = {
            .page = 0u,
            .sample = 9u,
            .cadence_rpm_valid = true,
            .cadence_rpm = 80u,
            .torque_dnm_valid = true,
            .torque_dnm = 450u,
            .speed_ckph_valid = true,
            .speed_ckph = 2530u,
            .flags = 5u,
        },
    },
    {
        .name = "tuning_log_inputs_na",
        .received = {0x06C16B40u, 8u, {0x00, 0x09, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00}},
        .built = {0x06C16B40u, 8u, {0x00, 0x09, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00}},
        .expected = {
            .page = 0u,
            .sample = 9u,
            .cadence_rpm_valid = false,
            .cadence_rpm = 0u,
            .torque_dnm_valid = false,
            .torque_dnm = 0u,
            .speed_ckph_valid = false,
            .speed_ckph = 0u,
            .flags = 0u,
        },
    },
    {
        .name = "tuning_log_targets",
        .received = {0x06C16B40u, 8u, {0x01, 0x09, 0x4C, 0x1D, 0x6F, 0x02, 0x85, 0xFF}},
        .built = {0x06C16B40u, 8u, {0x01, 0x09, 0x4C, 0x1D, 0x6F, 0x02, 0x85, 0xFF}},
        .expected = {
            .page = 1u,
            .sample = 9u,
            .f_e4 = 7500u,
            .phase_target_da = 623,
            .battery_target_da = -123,
        },
    },
    {
        .name = "tuning_log_output",
        .received = {0x06C16B40u, 8u, {0x02, 0x09, 0xD4, 0xFE, 0x94, 0x26, 0x01, 0x04}},
        .built = {0x06C16B40u, 8u, {0x02, 0x09, 0xD4, 0xFE, 0x94, 0x26, 0x01, 0x04}},
        .expected = {
            .page = 2u,
            .sample = 9u,
            .phase_cmd_da = -300,
            .limit_scale_e4 = 9876u,
            .bound = 1u,
            .limit_reason = 4u,
        },
    },
};

static const char *check_tuning_log(const tuning_log_vector_t *vector) {
  const cycleiq_tuning_log_t *expected = &vector->expected;

  for (int fill = 0; fill <= 1; fill++) {
    cycleiq_tuning_log_t got;
    memset(&got, fill, sizeof(got));
    const cycleiq_tuning_log_t before = got;
    if (!cycleiq_read_tuning_log(&vector->received, &got)) {
      return "cycleiq_read_tuning_log() rejects it";
    }
    if (got.page != expected->page) {
      return "cycleiq_read_tuning_log() gets page wrong";
    }
    if (got.sample != expected->sample) {
      return "cycleiq_read_tuning_log() gets sample wrong";
    }
    if (got.cadence_rpm_valid != (expected->page == 0u ? expected->cadence_rpm_valid : before.cadence_rpm_valid)) {
      return "cycleiq_read_tuning_log() gets cadence_rpm_valid wrong";
    }
    if (got.cadence_rpm != (expected->page == 0u ? expected->cadence_rpm : before.cadence_rpm)) {
      return "cycleiq_read_tuning_log() gets cadence_rpm wrong";
    }
    if (got.f_e4 != (expected->page == 1u ? expected->f_e4 : before.f_e4)) {
      return "cycleiq_read_tuning_log() gets f_e4 wrong";
    }
    if (got.phase_cmd_da != (expected->page == 2u ? expected->phase_cmd_da : before.phase_cmd_da)) {
      return "cycleiq_read_tuning_log() gets phase_cmd_da wrong";
    }
    if (got.torque_dnm_valid != (expected->page == 0u ? expected->torque_dnm_valid : before.torque_dnm_valid)) {
      return "cycleiq_read_tuning_log() gets torque_dnm_valid wrong";
    }
    if (got.torque_dnm != (expected->page == 0u ? expected->torque_dnm : before.torque_dnm)) {
      return "cycleiq_read_tuning_log() gets torque_dnm wrong";
    }
    if (got.phase_target_da != (expected->page == 1u ? expected->phase_target_da : before.phase_target_da)) {
      return "cycleiq_read_tuning_log() gets phase_target_da wrong";
    }
    if (got.limit_scale_e4 != (expected->page == 2u ? expected->limit_scale_e4 : before.limit_scale_e4)) {
      return "cycleiq_read_tuning_log() gets limit_scale_e4 wrong";
    }
    if (got.speed_ckph_valid != (expected->page == 0u ? expected->speed_ckph_valid : before.speed_ckph_valid)) {
      return "cycleiq_read_tuning_log() gets speed_ckph_valid wrong";
    }
    if (got.speed_ckph != (expected->page == 0u ? expected->speed_ckph : before.speed_ckph)) {
      return "cycleiq_read_tuning_log() gets speed_ckph wrong";
    }
    if (got.battery_target_da != (expected->page == 1u ? expected->battery_target_da : before.battery_target_da)) {
      return "cycleiq_read_tuning_log() gets battery_target_da wrong";
    }
    if (got.bound != (expected->page == 2u ? expected->bound : before.bound)) {
      return "cycleiq_read_tuning_log() gets bound wrong";
    }
    if (got.flags != (expected->page == 0u ? expected->flags : before.flags)) {
      return "cycleiq_read_tuning_log() gets flags wrong";
    }
    if (got.limit_reason != (expected->page == 2u ? expected->limit_reason : before.limit_reason)) {
      return "cycleiq_read_tuning_log() gets limit_reason wrong";
    }
  }

  cycleiq_frame_t built;
  memset(&built, 0xFF, sizeof(built));
  if (!cycleiq_build_tuning_log(&built, expected)) {
    return "cycleiq_build_tuning_log() refuses its values";
  }
  if (!same_frame(&built, &vector->built)) {
    return "cycleiq_build_tuning_log() builds another frame";
  }
  return NULL;
}

/* Frames that every reader must reject */

typedef struct {
  const char *name;
  cycleiq_frame_t received;
} reject_vector_t;

static const reject_vector_t reject_vectors[] = {
    {
        .name = "heartbeat_id_source_is_esc",
        .received = {0x00C16B01u, 8u, {0x01, 0x02, 0xC8, 0xEF, 0xBE, 0x00, 0x00, 0x00}},
    },
    {
        .name = "heartbeat_empty",
        .received = {0x00C16A01u, 0u, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    },
    {
        .name = "command_seq_zero",
        .received = {0x00C16A03u, 8u, {0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    },
    {
        .name = "config_request_op_unknown",
        .received = {0x04C16A30u, 8u, {0x13, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00}},
    },
    {
        .name = "config_request_txn_zero",
        .received = {0x04C16A30u, 8u, {0x00, 0x02, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00}},
    },
    {
        .name = "state_ride_mode_unknown",
        .received = {0x01C16B10u, 8u, {0x02, 0x42, 0x00, 0x00, 0x00, 0x00, 0x07, 0x01}},
    },
    {
        .name = "state_power_state_unknown",
        .received = {0x01C16B10u, 8u, {0x02, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x07, 0x01}},
    },
    {
        .name = "state_7_bytes",
        .received = {0x01C16B10u, 7u, {0x02, 0x40, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00}},
    },
    {
        .name = "live_speed_above_range",
        .received = {0x02C16B11u, 8u, {0x99, 0x3A, 0x2C, 0x01, 0x7B, 0x00, 0xC8, 0x00}},
    },
    {
        .name = "live_speed_just_below_na",
        .received = {0x02C16B11u, 8u, {0xFE, 0xFF, 0x2C, 0x01, 0x7B, 0x00, 0xC8, 0x00}},
    },
    {
        .name = "live_7_bytes",
        .received = {0x02C16B11u, 7u, {0xE2, 0x09, 0x2C, 0x01, 0x7B, 0x00, 0xC8, 0x00}},
    },
    {
        .name = "live_id_message_bit_off",
        .received = {0x02C16B01u, 8u, {0xE2, 0x09, 0x2C, 0x01, 0x7B, 0x00, 0xC8, 0x00}},
    },
    {
        .name = "live_id_source_bit_off",
        .received = {0x02C16A11u, 8u, {0xE2, 0x09, 0x2C, 0x01, 0x7B, 0x00, 0xC8, 0x00}},
    },
    {
        .name = "live_id_block_bit_off",
        .received = {0x02C06B11u, 8u, {0xE2, 0x09, 0x2C, 0x01, 0x7B, 0x00, 0xC8, 0x00}},
    },
    {
        .name = "live_id_priority_bit_off",
        .received = {0x03C16B11u, 8u, {0xE2, 0x09, 0x2C, 0x01, 0x7B, 0x00, 0xC8, 0x00}},
    },
    {
        .name = "live_id_top_bit_off",
        .received = {0x12C16B11u, 8u, {0xE2, 0x09, 0x2C, 0x01, 0x7B, 0x00, 0xC8, 0x00}},
    },
    {
        .name = "rider_cadence_above_range",
        .received = {0x03C16B12u, 8u, {0xFB, 0xC2, 0x01, 0x7A, 0x01, 0x01, 0x00, 0x00}},
    },
    {
        .name = "rider_torque_above_range",
        .received = {0x03C16B12u, 8u, {0x50, 0x89, 0x13, 0x7A, 0x01, 0x01, 0x00, 0x00}},
    },
    {
        .name = "rider_power_above_range",
        .received = {0x03C16B12u, 8u, {0x50, 0xC2, 0x01, 0x89, 0x13, 0x01, 0x00, 0x00}},
    },
    {
        .name = "battery_soc_above_range",
        .received = {0x03C16B13u, 8u, {0x65, 0x72, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00}},
    },
    {
        .name = "battery_voltage_above_range",
        .received = {0x03C16B13u, 8u, {0x57, 0x21, 0x4E, 0x00, 0x00, 0x00, 0x00, 0x00}},
    },
    {
        .name = "thermals_motor_below_range",
        .received = {0x03C16B14u, 8u, {0xD7, 0x1E, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    },
    {
        .name = "thermals_fet_below_range",
        .received = {0x03C16B14u, 8u, {0x1E, 0xD7, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    },
    {
        .name = "counters_page_unknown",
        .received = {0x03C16B15u, 8u, {0x05, 0x34, 0x12, 0x31, 0xD4, 0x00, 0x00, 0x00}},
    },
    {
        .name = "counters_boot_id_zero",
        .received = {0x03C16B15u, 8u, {0x00, 0x00, 0x00, 0x78, 0x56, 0x34, 0x12, 0x00}},
    },
    {
        .name = "info_page_unknown",
        .received = {0x03C16B16u, 8u, {0x03, 0x23, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00}},
    },
    {
        .name = "info_boot_id_zero",
        .received = {0x03C16B16u, 8u, {0x00, 0x01, 0x02, 0x02, 0x00, 0x00, 0x07, 0x01}},
    },
    {
        .name = "info_gear_count_zero",
        .received = {0x03C16B16u, 8u, {0x01, 0x03, 0x0E, 0x9F, 0x03, 0x00, 0x75, 0x01}},
    },
    {
        .name = "info_gear_count_above_range",
        .received = {0x03C16B16u, 8u, {0x01, 0x03, 0x0E, 0x9F, 0x03, 0x10, 0x75, 0x01}},
    },
    {
        .name = "config_response_op_unknown",
        .received = {0x04C16B31u, 8u, {0x35, 0x02, 0x01, 0x00, 0xFA, 0x00, 0x00, 0x00}},
    },
    {
        .name = "config_response_kind_unknown",
        .received = {0x04C16B31u, 8u, {0x32, 0x02, 0x01, 0x00, 0x03, 0x01, 0x04, 0x03}},
    },
    {
        .name = "config_response_decimals_above_range",
        .received = {0x04C16B31u, 8u, {0x32, 0x02, 0x01, 0x00, 0x02, 0x07, 0x04, 0x03}},
    },
    {
        .name = "tuning_log_page_unknown",
        .received = {0x06C16B40u, 8u, {0x03, 0x09, 0xD4, 0xFE, 0x94, 0x26, 0x01, 0x04}},
    },
    {
        .name = "tuning_log_f_above_range",
        .received = {0x06C16B40u, 8u, {0x01, 0x09, 0x11, 0x27, 0x6F, 0x02, 0x85, 0xFF}},
    },
    {
        .name = "tuning_log_limit_scale_above_range",
        .received = {0x06C16B40u, 8u, {0x02, 0x09, 0xD4, 0xFE, 0x11, 0x27, 0x01, 0x04}},
    },
};

static const char *check_reject(const reject_vector_t *vector) {
  cycleiq_heartbeat_t heartbeat;
  if (cycleiq_read_heartbeat(&vector->received, &heartbeat)) {
    return "cycleiq_read_heartbeat() accepts it";
  }
  cycleiq_off_t off;
  if (cycleiq_read_off(&vector->received, &off)) {
    return "cycleiq_read_off() accepts it";
  }
  cycleiq_command_t command;
  if (cycleiq_read_command(&vector->received, &command)) {
    return "cycleiq_read_command() accepts it";
  }
  cycleiq_walk_t walk;
  if (cycleiq_read_walk(&vector->received, &walk)) {
    return "cycleiq_read_walk() accepts it";
  }
  cycleiq_config_request_t config_request;
  if (cycleiq_read_config_request(&vector->received, &config_request)) {
    return "cycleiq_read_config_request() accepts it";
  }
  cycleiq_state_t state;
  if (cycleiq_read_state(&vector->received, &state)) {
    return "cycleiq_read_state() accepts it";
  }
  cycleiq_live_t live;
  if (cycleiq_read_live(&vector->received, &live)) {
    return "cycleiq_read_live() accepts it";
  }
  cycleiq_rider_t rider;
  if (cycleiq_read_rider(&vector->received, &rider)) {
    return "cycleiq_read_rider() accepts it";
  }
  cycleiq_battery_t battery;
  if (cycleiq_read_battery(&vector->received, &battery)) {
    return "cycleiq_read_battery() accepts it";
  }
  cycleiq_thermals_t thermals;
  if (cycleiq_read_thermals(&vector->received, &thermals)) {
    return "cycleiq_read_thermals() accepts it";
  }
  cycleiq_counters_t counters;
  if (cycleiq_read_counters(&vector->received, &counters)) {
    return "cycleiq_read_counters() accepts it";
  }
  cycleiq_info_t info;
  if (cycleiq_read_info(&vector->received, &info)) {
    return "cycleiq_read_info() accepts it";
  }
  cycleiq_config_response_t config_response;
  if (cycleiq_read_config_response(&vector->received, &config_response)) {
    return "cycleiq_read_config_response() accepts it";
  }
  cycleiq_tuning_log_t tuning_log;
  if (cycleiq_read_tuning_log(&vector->received, &tuning_log)) {
    return "cycleiq_read_tuning_log() accepts it";
  }
  return NULL;
}

/* Returns 1 for a failing vector, 0 for one that passes (why is NULL). */
static int count_failure(void (*report)(const char *name, const char *why),
                         const char *name, const char *why) {
  if (why == NULL) {
    return 0;
  }
  report(name, why);
  return 1;
}

int cycleiq_vectors_run(void (*report)(const char *name, const char *why)) {
  int failures = 0;
  for (size_t i = 0; i < COUNT_OF(heartbeat_vectors); i++) {
    failures += count_failure(report, heartbeat_vectors[i].name,
                              check_heartbeat(&heartbeat_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(off_vectors); i++) {
    failures += count_failure(report, off_vectors[i].name,
                              check_off(&off_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(command_vectors); i++) {
    failures += count_failure(report, command_vectors[i].name,
                              check_command(&command_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(walk_vectors); i++) {
    failures += count_failure(report, walk_vectors[i].name,
                              check_walk(&walk_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(config_request_vectors); i++) {
    failures += count_failure(report, config_request_vectors[i].name,
                              check_config_request(&config_request_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(state_vectors); i++) {
    failures += count_failure(report, state_vectors[i].name,
                              check_state(&state_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(live_vectors); i++) {
    failures += count_failure(report, live_vectors[i].name,
                              check_live(&live_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(rider_vectors); i++) {
    failures += count_failure(report, rider_vectors[i].name,
                              check_rider(&rider_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(battery_vectors); i++) {
    failures += count_failure(report, battery_vectors[i].name,
                              check_battery(&battery_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(thermals_vectors); i++) {
    failures += count_failure(report, thermals_vectors[i].name,
                              check_thermals(&thermals_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(counters_vectors); i++) {
    failures += count_failure(report, counters_vectors[i].name,
                              check_counters(&counters_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(info_vectors); i++) {
    failures += count_failure(report, info_vectors[i].name,
                              check_info(&info_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(config_response_vectors); i++) {
    failures += count_failure(report, config_response_vectors[i].name,
                              check_config_response(&config_response_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(tuning_log_vectors); i++) {
    failures += count_failure(report, tuning_log_vectors[i].name,
                              check_tuning_log(&tuning_log_vectors[i]));
  }
  for (size_t i = 0; i < COUNT_OF(reject_vectors); i++) {
    failures += count_failure(report, reject_vectors[i].name,
                              check_reject(&reject_vectors[i]));
  }
  return failures;
}
