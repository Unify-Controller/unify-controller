/**
 * @file hs_buttons.h
 * @brief Handset digital input driver: GPIO setup and raw sampling.
 *
 * Debouncing is not done here. This driver only produces a raw "pressed"
 * bitmask; the input task feeds it to the shared debouncer.
 */
#pragma once

#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief Validate the pin map and configure every button GPIO as an input
 *        with its internal pull-up.
 *
 * @return ESP_OK, ESP_ERR_INVALID_ARG if the pin map is invalid (unassigned,
 *         duplicate or non-existent pin), or an error from gpio_config().
 */
esp_err_t hs_buttons_init(void);

/**
 * @brief Sample all buttons at once.
 *
 * Reads both GPIO input registers back to back, so all inputs come from the
 * same instant (within a few CPU cycles). Safe to call from any task; not ISR
 * critical. Execution time is well under 1 us.
 *
 * @return Bitmask indexed by unify_button_t, bit = 1 when the button is pressed.
 */
uint32_t hs_buttons_sample(void);

#ifdef __cplusplus
}
#endif
