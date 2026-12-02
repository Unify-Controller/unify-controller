/**
 * @file hs_input_task.h
 * @brief The handset's real-time input loop. It reads, debounces and
 *        converts every input CONFIG_UNIFY_INPUT_RATE_HZ times a second
 *        (default 1000).
 *
 * How the timing works
 * --------------------
 * A hardware timer fires once per cycle. Its interrupt function (ISR) only
 * wakes the input task with a task notification; all the work happens in
 * the task, which runs at high priority on core 1 (core 0 is left for the
 * Wi-Fi/ESP-NOW radio). Each cycle, with typical times:
 *
 *   1. snapshot all button GPIOs           (< 1 us)
 *   2. debounce                            (< 2 us)
 *   3. read stick X/Y with oversampling    (~ 80-160 us at 4x)
 *   4. normalize + 8-way quantize          (< 5 us)
 *   5. save a snapshot for other tasks     (critical section, < 1 us)
 *
 * Other code (the serial printing now; USB and radio later) calls
 * hs_input_task_get_latest() from any task to get a consistent copy.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "unify/stick.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** One consistent snapshot of every handset input. */
typedef struct
{
    uint32_t seq;         /**< Increments every input cycle; wraps. */
    int64_t timestamp_us; /**< esp_timer time when the cycle sampled its inputs. */
    uint16_t buttons;     /**< Debounced buttons, bits per unify_button_t, 1 = pressed. */
    uint16_t raw_x;       /**< Stick X, raw 12-bit ADC counts. */
    uint16_t raw_y;       /**< Stick Y, raw 12-bit ADC counts. */
    int16_t x;            /**< Stick X normalized, +right, +/-UNIFY_STICK_MAX. */
    int16_t y;            /**< Stick Y normalized, +forward, +/-UNIFY_STICK_MAX. */
    unify_dir8_t dir;     /**< 8-way direction, UNIFY_DIR_NONE inside the dead zone. */
} hs_input_state_t;

/** Health counters for the input pipeline. */
typedef struct
{
    uint32_t cycles;         /**< Completed input cycles. */
    uint32_t missed_cycles;  /**< Timer ticks that arrived while a cycle was still running. */
    uint32_t timer_timeouts; /**< Cycles where the timer tick never arrived (timer fault). */
    uint32_t adc_errors;     /**< Failed ADC reads (last good value was reused). */
    uint32_t cycle_max_us; /**< Longest cycle since the last hs_input_task_get_stats(reset=true). */
    bool stick_calibrated; /**< false if boot rest-position measurement failed. */
} hs_input_stats_t;

/**
 * @brief Initialize the drivers, measure the stick rest position and start
 *        the input task. Call once from app_main().
 *
 * The stick must be untouched for the first ~100 ms after boot.
 */
esp_err_t hs_input_task_start(void);

/** @brief Copy the most recent input snapshot. Safe from any task. */
void hs_input_task_get_latest(hs_input_state_t *out);

/**
 * @brief Copy the health counters.
 * @param reset_max  If true, cycle_max_us restarts from zero after the copy.
 */
void hs_input_task_get_stats(hs_input_stats_t *out, bool reset_max);

#ifdef __cplusplus
}
#endif
