/**
 * @file hs_stick.h
 * @brief Handset thumbstick driver: ADC1 one-shot sampling with oversampling.
 *
 * Returns raw 12-bit counts. The stick is a ratiometric potentiometer across
 * the 3.3 V rail, so raw counts are used directly with a per-axis
 * center/span calibration; converting to millivolts would add work without
 * improving accuracy for this sensor.
 */
#pragma once

#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @brief Create the ADC1 one-shot unit and configure both stick channels. */
esp_err_t hs_stick_init(void);

/**
 * @brief Read both axes, each averaged over CONFIG_UNIFY_ADC_OVERSAMPLE conversions.
 *
 * Must be called from task context (ADC one-shot reads block briefly).
 *
 * @param[out] raw_x  X axis, 0..4095.
 * @param[out] raw_y  Y axis, 0..4095.
 * @return ESP_OK, or the first ADC error. On error the outputs hold the last
 *         good reading so callers never see garbage.
 */
esp_err_t hs_stick_read(uint16_t *raw_x, uint16_t *raw_y);

#ifdef __cplusplus
}
#endif
