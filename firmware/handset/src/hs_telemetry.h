/**
 * @file hs_telemetry.h
 * @brief Low-priority task that streams input state on the console.
 *
 * Two formats, chosen in menuconfig (see docs/handset/FIRMWARE_DESIGN.md):
 *
 * Readable (default): one line per change, nothing while inputs are steady.
 *
 *   Index L pressed
 *   Index L released
 *   Stick Up-Right
 *   Stick centered
 *   WARNING: input timing problem ...   (only if health counters are non-zero)
 *
 * CSV (stable, machine-parseable):
 *
 *   $IN,<seq>,<t_ms>,<buttons_hex>,<raw_x>,<raw_y>,<x>,<y>,<dir>
 *   $ST,<cycles>,<missed>,<timeouts>,<adc_err>,<cycle_max_us>,<stick_cal>
 *
 * $IN is emitted at CONFIG_UNIFY_TELEMETRY_RATE_HZ, $ST once per second.
 */
#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Start the telemetry task. No-op if telemetry is disabled in menuconfig. */
esp_err_t hs_telemetry_start(void);

#ifdef __cplusplus
}
#endif
