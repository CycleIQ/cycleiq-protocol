<!-- Generated from dbc/cycleiq.dbc by tools/regen.py. Do not edit. -->

# CycleIQ protocol v1: frames

The layout of every protocol v1 frame, generated from
[`dbc/cycleiq.dbc`](../dbc/cycleiq.dbc). When frames are sent and how each side
behaves is in [`spec.md`](spec.md).

- Every frame is classic CAN with a 29-bit extended ID and 8 data bytes. Bits
  not listed are reserved: senders write 0, readers ignore them.
- **Bits** is `start|length`, little-endian, counted from the least significant
  bit of byte 0.
- **Type** is `u` (unsigned) or `i` (two's complement) and the length in bits,
  or `bool`.
- **Unit** is what one raw step is worth. Range, NA and named values are raw.
- **Range** is what readers accept, besides NA. Any other value rejects the
  whole frame.
- **NA** is the raw value that means "not available".
- **Page** is the value of the multiplexing signal for which the signal is
  present.

## Messages

| Message | ID | Priority | Sender | Period |
| --- | --- | --- | --- | --- |
| [HEARTBEAT](#heartbeat) | `0x00C16A01` | 0 | DISPLAY | 100 ms |
| [OFF](#off) | `0x00C16A02` | 0 | DISPLAY | none |
| [COMMAND](#command) | `0x00C16A03` | 0 | DISPLAY | none |
| [WALK](#walk) | `0x00C16A04` | 0 | DISPLAY | 100 ms |
| [CONFIG_REQUEST](#config_request) | `0x04C16A30` | 4 | DISPLAY | none |
| [STATE](#state) | `0x01C16B10` | 1 | ESC | 500 ms |
| [LIVE](#live) | `0x02C16B11` | 2 | ESC | 50 ms |
| [RIDER](#rider) | `0x03C16B12` | 3 | ESC | 100 ms |
| [BATTERY](#battery) | `0x03C16B13` | 3 | ESC | 1000 ms |
| [THERMALS](#thermals) | `0x03C16B14` | 3 | ESC | 1000 ms |
| [COUNTERS](#counters) | `0x03C16B15` | 3 | ESC | 1000 ms |
| [INFO](#info) | `0x03C16B16` | 3 | ESC | none |
| [CONFIG_RESPONSE](#config_response) | `0x04C16B31` | 4 | ESC | none |
| [TUNING_LOG](#tuning_log) | `0x06C16B40` | 6 | ESC | 20 ms |

## HEARTBEAT

ID `0x00C16A01`, priority 0, sender DISPLAY, period 100 ms.

Every 100 ms from power-on until OFF.

| Signal | Bits | Type | Range | Meaning |
| --- | --- | --- | --- | --- |
| `proto_major` | 0\|8 | u8 | 0 to 255 | The display's protocol major. |
| `proto_minor` | 8\|8 | u8 | 0 to 255 | The display's protocol minor. |
| `seq` | 16\|8 | u8 | 0 to 255 | +1 per heartbeat, wraps 255 to 0. |
| `esc_boot_id` | 24\|16 | u16 | 0 to 65535 | The ESC boot id the display last saw; 0 = none. |

## OFF

ID `0x00C16A02`, priority 0, sender DISPLAY, period none.

Three times, 50 ms apart, on switch-off.

| Signal | Bits | Type | Range | Meaning |
| --- | --- | --- | --- | --- |
| `reason` | 0\|8 | u8 | 0 to 255 | `0` RIDER, `1` DISPLAY_AUTO_OFF |

## COMMAND

ID `0x00C16A03`, priority 0, sender DISPLAY, period none.

On a button press; resent every 100 ms until STATE echoes seq, up to 5 times.

| Signal | Bits | Type | Range | Meaning |
| --- | --- | --- | --- | --- |
| `seq` | 0\|8 | u8 | 1 to 255 | Command number, wraps 255 to 1; 0 is never sent. |
| `cmd` | 8\|8 | u8 | 0 to 255 | `1` GEAR_UP, `2` GEAR_DOWN, `3` SET_MODE, `4` SET_RIDE_MODE, `5` SYNC |
| `arg` | 16\|8 | u8 | 0 to 255 | SET_MODE: an assist mode. SET_RIDE_MODE: a ride mode. Otherwise 0. |

## WALK

ID `0x00C16A04`, priority 0, sender DISPLAY, period 100 ms.

Every 100 ms while walk is held.

| Signal | Bits | Type | Range | Meaning |
| --- | --- | --- | --- | --- |
| `counter` | 0\|8 | u8 | 0 to 255 | +1 per frame, wraps 255 to 0. |

## CONFIG_REQUEST

ID `0x04C16A30`, priority 4, sender DISPLAY, period none, multiplexed by `op`.

On demand, one transaction at a time; resent after 200 ms without a full response, up to 3 times.

| Signal | Bits | Type | Range | Page | Meaning |
| --- | --- | --- | --- | --- | --- |
| `op` | 0\|4 | u4 | 0 to 2 | all | `0` READ, `1` WRITE, `2` DESCRIBE |
| `txn` | 4\|4 | u4 | 1 to 15 | all | Transaction number, wraps 15 to 1. |
| `param_id` | 8\|16 | u16 | 0 to 65535 | all | Rider parameter id. |
| `value` | 24\|32 | i32 | -2147483648 to 2147483647 | 1 WRITE | The new value, in the parameter's own scale. |

## STATE

ID `0x01C16B10`, priority 1, sender ESC, period 500 ms.

Every 500 ms, on any change and after each command.

| Signal | Bits | Type | Range | Meaning |
| --- | --- | --- | --- | --- |
| `gear` | 0\|4 | u4 | 0 to 15 | Applied gear; 0 = no assist. |
| `mode` | 4\|4 | u4 | 0 to 15 | Applied assist mode. `0` PAS, `1` TORQUE, `2` HYBRID |
| `ride_mode` | 8\|2 | u2 | 0 to 1 | `0` NORMAL, `1` MOUNTAIN |
| `walk_active` | 10\|1 | bool | 0 to 1 | Walk is driving the motor. |
| `brake` | 11\|1 | bool | 0 to 1 | Brake input active; 0 when no brake input is fitted. |
| `throttle` | 12\|1 | bool | 0 to 1 | Reserved, always 0 in v1. |
| `power_state` | 13\|3 | u3 | 0 to 5 | `0` BOOT, `1` SELFTEST, `2` READY, `3` HOLD, `4` DEGRADED, `5` FAULT |
| `limit_reason` | 16\|8 | u8 | 0 to 255 | `0` NONE, `1` SPEED_LIMIT, `2` BATTERY_LIMIT, `3` MOTOR_THERMAL, `4` FET_THERMAL, `5` LOW_VOLTAGE, `6` STALL, `7` TRACTION, `8` WHEEL_SENSOR_LOST, `9` MOTOR_TEMP_UNKNOWN |
| `faults` | 24\|16 | u16 | 0 to 65535 | Latched faults: bit n is entry n of FaultBit. |
| `vesc_fault` | 40\|8 | u8 | 0 to 255 | VESC's mc_fault_code; 0 = none. |
| `cmd_seq` | 48\|8 | u8 | 0 to 255 | Number of the last command received; 0 = none since BOOT. |
| `cmd_result` | 56\|4 | u4 | 0 to 15 | Result of command cmd_seq. `0` NONE, `1` APPLIED, `2` AT_LIMIT, `3` UNAVAILABLE, `4` OUTSIDE_WINDOW, `5` NOT_READY, `6` INVALID |

## LIVE

ID `0x02C16B11`, priority 2, sender ESC, period 50 ms.

| Signal | Bits | Type | Unit | Range | NA | Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `speed_ckph` | 0\|16 | u16 | 0.01 km/h | 0 to 15000 | 65535 | Displayed speed: wheel sensor when fresh, else motor. |
| `power_w` | 16\|16 | i16 | W | -32768 to 32767 |  | Battery power, positive when drawing. |
| `battery_current_da` | 32\|16 | i16 | 0.1 A | -32768 to 32767 |  | Battery current, positive when drawing. |
| `motor_current_da` | 48\|16 | i16 | 0.1 A | -32768 to 32767 |  | Motor phase current. |

## RIDER

ID `0x03C16B12`, priority 3, sender ESC, period 100 ms.

| Signal | Bits | Type | Unit | Range | NA | Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `cadence_rpm` | 0\|8 | u8 | rpm | 0 to 250 | 255 | Crank cadence. |
| `torque_dnm` | 8\|16 | u16 | 0.1 Nm | 0 to 5000 | 65535 | Rider torque. |
| `rider_power_w` | 24\|16 | u16 | W | 0 to 5000 | 65535 | Rider power from torque and cadence. |
| `pedalling` | 40\|1 | bool |  | 0 to 1 |  | The ESC considers the rider pedalling. |
| `backwards` | 41\|1 | bool |  | 0 to 1 |  | Pedalling backwards (2-wire PAS only). |

## BATTERY

ID `0x03C16B13`, priority 3, sender ESC, period 1000 ms.

| Signal | Bits | Type | Unit | Range | NA | Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `soc_pct` | 0\|8 | u8 | % | 0 to 100 | 255 | State of charge. |
| `voltage_cv` | 8\|16 | u16 | 0.01 V | 0 to 20000 |  | Battery voltage. |

## THERMALS

ID `0x03C16B14`, priority 3, sender ESC, period 1000 ms.

| Signal | Bits | Type | Unit | Range | NA | Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `motor_c` | 0\|8 | i8 | degC | -40 to 127 | -128 | Motor temperature. |
| `fet_c` | 8\|8 | i8 | degC | -40 to 127 | -128 | Controller (FET) temperature. |

## COUNTERS

ID `0x03C16B15`, priority 3, sender ESC, period 1000 ms, multiplexed by `counter`.

Each page once per second. Counters start at 0 at BOOT and only go up within a boot id.

| Signal | Bits | Type | Unit | Range | Page | Meaning |
| --- | --- | --- | --- | --- | --- | --- |
| `counter` | 0\|8 | u8 |  | 0 to 4 | all |  |
| `boot_id` | 8\|16 | u16 |  | 1 to 65535 | all |  |
| `distance_m` | 24\|32 | u32 | m | 0 to 4294967295 | 0 | Wheel distance. |
| `energy_drawn_mwh` | 24\|32 | u32 | mWh | 0 to 4294967295 | 1 | Energy drawn from the battery. |
| `energy_regen_mwh` | 24\|32 | u32 | mWh | 0 to 4294967295 | 2 | 0 in v1: no regen. |
| `charge_drawn_mah` | 24\|32 | u32 | mAh | 0 to 4294967295 | 3 | Charge drawn from the battery. |
| `charge_regen_mah` | 24\|32 | u32 | mAh | 0 to 4294967295 | 4 | 0 in v1: no regen. |

## INFO

ID `0x03C16B16`, priority 3, sender ESC, period none, multiplexed by `page`.

All pages at BOOT, on sync, on a boot-id mismatch and when page 1 changes.

| Signal | Bits | Type | Range | Page | Meaning |
| --- | --- | --- | --- | --- | --- |
| `page` | 0\|8 | u8 | 0 to 2 | all |  |
| `proto_major` | 8\|8 | u8 | 0 to 255 | 0 | The ESC's protocol major. |
| `proto_minor` | 16\|8 | u8 | 0 to 255 | 0 | The ESC's protocol minor. |
| `hw_variant` | 24\|8 | u8 | 0 to 255 | 0 | `0` UNKNOWN, `1` CYCLEIQ_MINI, `2` CYCLEIQ_75_100 |
| `boot_id` | 32\|16 | u16 | 1 to 65535 | 0 |  |
| `param_layout` | 48\|16 | u16 | 0 to 65535 | 0 | Parameter-layout version; changes whenever the rider index does. |
| `app_major` | 8\|8 | u8 | 0 to 255 | 1 | ESC app version: major, minor, patch. |
| `app_minor` | 16\|8 | u8 | 0 to 255 | 1 |  |
| `app_patch` | 24\|8 | u8 | 0 to 255 | 1 |  |
| `modes_available` | 32\|8 | u8 | 0 to 255 | 1 | Bit n set: assist mode n (STATE mode) is available. |
| `gear_count` | 40\|8 | u8 | 1 to 15 | 1 | Highest gear (5 in v1); gear 0 always exists. |
| `capabilities` | 48\|16 | u16 | 0 to 65535 | 1 | Bit n is entry n of CapabilityBit. |
| `rider_param_id_end` | 8\|16 | u16 | 0 to 65535 | 2 | One past the highest rider parameter id. |

## CONFIG_RESPONSE

ID `0x04C16B31`, priority 4, sender ESC, period none, multiplexed by `op`.

The answer to a request (three frames for DESCRIBE), or unsolicited when storing a write fails.

| Signal | Bits | Type | Range | Page | Meaning |
| --- | --- | --- | --- | --- | --- |
| `op` | 0\|4 | u4 | 0 to 4 | all | `0` READ, `1` WRITE, `2` DESC_META, `3` DESC_MIN, `4` DESC_MAX |
| `txn` | 4\|4 | u4 | 0 to 15 | all | The request's txn; 0 = unsolicited. |
| `param_id` | 8\|16 | u16 | 0 to 65535 | all |  |
| `status` | 24\|8 | u8 | 0 to 255 | all | `0` OK, `1` UNKNOWN_ID, `2` NOT_WRITABLE, `3` OUT_OF_RANGE, `4` NOT_NOW, `5` BUSY, `6` STORE_FAILED, `7` BAD_REQUEST |
| `read_value` | 32\|32 | i32 | -2147483648 to 2147483647 | 0 READ |  |
| `write_value` | 32\|32 | i32 | -2147483648 to 2147483647 | 1 WRITE | The value now in force. |
| `kind` | 32\|8 | u8 | 0 to 2 | 2 DESC_META | `0` INTEGER, `1` ENUM, `2` BOOL |
| `decimals` | 40\|8 | u8 | 0 to 6 | 2 DESC_META |  |
| `unit` | 48\|8 | u8 | 0 to 255 | 2 DESC_META | `0` NONE, `1` MM, `2` KM_H, `3` A, `4` AH, `5` V, `6` PERCENT, `7` S, `8` RPM, `9` NM, `10` W |
| `flags` | 56\|8 | u8 | 0 to 255 | 2 DESC_META | Bit n is entry n of ConfigFlagBit. |
| `min` | 32\|32 | i32 | -2147483648 to 2147483647 | 3 DESC_MIN |  |
| `max` | 32\|32 | i32 | -2147483648 to 2147483647 | 4 DESC_MAX |  |

## TUNING_LOG

ID `0x06C16B40`, priority 6, sender ESC, period 20 ms, multiplexed by `page`.

Opt-in: three pages per sample, one sample every 20 ms.

| Signal | Bits | Type | Unit | Range | NA | Page | Meaning |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `page` | 0\|8 | u8 |  | 0 to 2 |  | all |  |
| `sample` | 8\|8 | u8 |  | 0 to 255 |  | all | Sample number, wraps 255 to 0. |
| `cadence_rpm` | 16\|8 | u8 | rpm | 0 to 255 | 255 | 0 |  |
| `torque_dnm` | 24\|16 | u16 | 0.1 Nm | 0 to 65535 | 65535 | 0 |  |
| `speed_ckph` | 40\|16 | u16 | 0.01 km/h | 0 to 65535 | 65535 | 0 | Speed used for the cut-off. |
| `flags` | 56\|8 | u8 |  | 0 to 255 |  | 0 | Bit n is entry n of TuningFlagBit. |
| `f_e4` | 16\|16 | u16 | 1/10000 | 0 to 10000 |  | 1 | The mode's f. |
| `phase_target_da` | 32\|16 | i16 | 0.1 A | -32768 to 32767 |  | 1 | Ramped phase-current target. |
| `battery_target_da` | 48\|16 | i16 | 0.1 A | -32768 to 32767 |  | 1 | Ramped battery-current target. |
| `phase_cmd_da` | 16\|16 | i16 | 0.1 A | -32768 to 32767 |  | 2 | Final phase-current command. |
| `limit_scale_e4` | 32\|16 | u16 | 1/10000 | 0 to 10000 |  | 2 | Lowest limiter scale. |
| `bound` | 48\|8 | u8 |  | 0 to 255 |  | 2 | Which target bound the command. `0` PHASE_TARGET, `1` BATTERY_LIMIT |
| `limit_reason` | 56\|8 | u8 |  | 0 to 255 |  | 2 | `0` NONE, `1` SPEED_LIMIT, `2` BATTERY_LIMIT, `3` MOTOR_THERMAL, `4` FET_THERMAL, `5` LOW_VOLTAGE, `6` STALL, `7` TRACTION, `8` WHEEL_SENSOR_LOST, `9` MOTOR_TEMP_UNKNOWN |

## Bit names

The bits of the bit fields above, by the name their signal refers to.

### FaultBit

| Bit | Name |
| --- | --- |
| 0 | OUTPUT_NOT_FINITE |
| 1 | INPUT_FAULT |
| 2 | SENSOR_FAULT |
| 3 | STUCK_TORQUE |
| 4 | HALL_FAULT |
| 5 | VESC_FAULT |

### CapabilityBit

| Bit | Name |
| --- | --- |
| 0 | CONFIG_CHANNEL |
| 1 | TUNING_LOG |
| 2 | BRAKE_INPUT |
| 3 | THROTTLE |
| 4 | CADENCE_SENSOR |
| 5 | TORQUE_SENSOR |
| 6 | WHEEL_SPEED_SENSOR |

### ConfigFlagBit

| Bit | Name |
| --- | --- |
| 0 | APPLIES_AT_OFF_ON |
| 1 | STANDSTILL_ONLY |

### TuningFlagBit

| Bit | Name |
| --- | --- |
| 0 | PEDALLING |
| 1 | BRAKE |
| 2 | WALK_ACTIVE |
