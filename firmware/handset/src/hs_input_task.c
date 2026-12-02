/**
 * @file hs_input_task.c
 * @brief Handset input pipeline. See hs_input_task.h for the timing model.
 */
#include "hs_input_task.h"

#include <string.h>

#include "board.h"
#include "driver/gptimer.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hs_buttons.h"
#include "hs_stick.h"
#include "sdkconfig.h"
#include "unify/debounce.h"
#include "unify/handset_buttons.h"

static const char *TAG = "hs_input_task";

#define INPUT_TASK_STACK    4096
#define INPUT_TASK_PRIO     (configMAX_PRIORITIES - 2)
#define INPUT_TASK_CORE     1
#define TIMER_RESOLUTION_HZ 1000000u
/** Give up waiting for a tick after this long and count a timer fault. */
#define TICK_TIMEOUT_MS 10
#define CENTER_ATTEMPTS 5

/* ---- State shared between the input task and consumers ------------------- */
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static hs_input_state_t s_latest;
static hs_input_stats_t s_stats;

/* ---- Owned by the input task only ---------------------------------------- */
static TaskHandle_t s_task;
static gptimer_handle_t s_timer;
static unify_debounce_t s_debounce;
static unify_axis_cal_t s_cal_x;
static unify_axis_cal_t s_cal_y;
static const unify_dir8_cfg_t s_dir_cfg = UNIFY_DIR8_CFG_DEFAULT;

/* ------------------------------------------------------------------------- */

/** Timer ISR: wake the input task, nothing else. Lives in IRAM so it keeps
 *  running while flash is busy. */
static bool IRAM_ATTR on_timer_alarm(gptimer_handle_t timer,
                                     const gptimer_alarm_event_data_t *edata, void *ctx)
{
    (void)timer;
    (void)edata;
    (void)ctx;
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(s_task, &woken);
    return woken == pdTRUE;
}

/** Create and start the periodic timer. Called from the input task so the
 *  interrupt is allocated on the same core as the task. */
static esp_err_t start_timer(void)
{
    const gptimer_config_t cfg = {
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = TIMER_RESOLUTION_HZ,
    };
    ESP_RETURN_ON_ERROR(gptimer_new_timer(&cfg, &s_timer), TAG, "new timer");

    const gptimer_event_callbacks_t cbs = {.on_alarm = on_timer_alarm};
    ESP_RETURN_ON_ERROR(gptimer_register_event_callbacks(s_timer, &cbs, NULL), TAG, "callbacks");

    const gptimer_alarm_config_t alarm = {
        .alarm_count = TIMER_RESOLUTION_HZ / CONFIG_UNIFY_INPUT_RATE_HZ,
        .reload_count = 0,
        .flags.auto_reload_on_alarm = true,
    };
    ESP_RETURN_ON_ERROR(gptimer_set_alarm_action(s_timer, &alarm), TAG, "alarm");
    ESP_RETURN_ON_ERROR(gptimer_enable(s_timer), TAG, "enable");
    return gptimer_start(s_timer);
}

/** Measure both axes' rest position; retries while the stick is moving. */
static bool measure_center(uint16_t *center_x, uint16_t *center_y)
{
    for (int attempt = 1; attempt <= CENTER_ATTEMPTS; ++attempt)
    {
        unify_center_sampler_t ax;
        unify_center_sampler_t ay;
        unify_center_reset(&ax);
        unify_center_reset(&ay);

        for (int i = 0; i < CONFIG_UNIFY_STICK_CENTER_SAMPLES; ++i)
        {
            uint16_t rx;
            uint16_t ry;
            if (hs_stick_read(&rx, &ry) == ESP_OK)
            {
                unify_center_add(&ax, rx);
                unify_center_add(&ay, ry);
            }
            vTaskDelay(pdMS_TO_TICKS(1));
        }

        if (unify_center_result(&ax, CONFIG_UNIFY_STICK_CENTER_MAX_SPREAD, center_x) &&
            unify_center_result(&ay, CONFIG_UNIFY_STICK_CENTER_MAX_SPREAD, center_y))
        {
            return true;
        }
        ESP_LOGW(TAG,
                 "stick moving or noisy during rest measurement (X %u-%u, Y %u-%u), "
                 "attempt %d/%d - don't touch the stick",
                 ax.raw_min,
                 ax.raw_max,
                 ay.raw_min,
                 ay.raw_max,
                 attempt,
                 CENTER_ATTEMPTS);
    }
    return false;
}

/**
 * Measure the stick's rest position and build the X/Y calibration.
 *
 * If the measurement fails (stick touched or disconnected), fall back to
 * mid-scale so the handset still boots, and record the failure in s_stats so
 * telemetry can report it.
 */
static void calibrate_stick(void)
{
    uint16_t cx = BOARD_STICK_RAW_CENTER;
    uint16_t cy = BOARD_STICK_RAW_CENTER;
    const bool ok = measure_center(&cx, &cy);
    if (!ok)
    {
        ESP_LOGE(TAG, "rest measurement failed; using mid-scale fallback");
        cx = BOARD_STICK_RAW_CENTER;
        cy = BOARD_STICK_RAW_CENTER;
    }

    s_cal_x = (unify_axis_cal_t){
        .raw_min = BOARD_STICK_RAW_MIN,
        .center = cx,
        .raw_max = BOARD_STICK_RAW_MAX,
        .invert = BOARD_STICK_X_INVERT,
    };
    s_cal_y = (unify_axis_cal_t){
        .raw_min = BOARD_STICK_RAW_MIN,
        .center = cy,
        .raw_max = BOARD_STICK_RAW_MAX,
        .invert = BOARD_STICK_Y_INVERT,
    };

    if (!unify_axis_cal_valid(&s_cal_x) || !unify_axis_cal_valid(&s_cal_y))
    {
        /* A rest position outside the travel limits means a wiring fault.
         * Invalid calibration makes unify_axis_normalize() return 0, so the
         * stick produces no movement instead of a stuck direction. */
        ESP_LOGE(
            TAG, "rest position outside travel limits (X %u, Y %u): check stick wiring", cx, cy);
    }

    taskENTER_CRITICAL(&s_lock);
    s_stats.stick_calibrated = ok;
    taskEXIT_CRITICAL(&s_lock);

    ESP_LOGI(TAG, "stick rest X=%u Y=%u (%s)", cx, cy, ok ? "measured" : "fallback");
}

/**
 * The real-time input task (one cycle per timer tick, forever).
 *
 * Setup: calibrate the stick, start the timer, register with the watchdog.
 * Each cycle: wait for the timer, sample + debounce buttons, read + normalize
 * the stick, then publish a snapshot and update the health counters.
 * See the timing model in hs_input_task.h.
 *
 * @param arg  Unused (required by the FreeRTOS task signature).
 */
static void input_task(void *arg)
{
    (void)arg;

    /* The ISR notifies s_task; make sure it is set before the timer starts,
     * independent of when xTaskCreatePinnedToCore() writes it. */
    s_task = xTaskGetCurrentTaskHandle();
    calibrate_stick();
    ESP_ERROR_CHECK(start_timer());
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));
    ESP_LOGI(TAG,
             "running at %d Hz, debounce %d samples",
             CONFIG_UNIFY_INPUT_RATE_HZ,
             CONFIG_UNIFY_DEBOUNCE_WINDOW);

    hs_input_state_t st = {.dir = UNIFY_DIR_NONE};

    for (;;)
    {
        const uint32_t ticks = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(TICK_TIMEOUT_MS));
        const int64_t t0 = esp_timer_get_time();

        /* 1-2. Buttons: snapshot then debounce. */
        unify_debounce_update(&s_debounce, hs_buttons_sample());

        /* 3. Stick. */
        uint16_t rx;
        uint16_t ry;
        const esp_err_t adc_err = hs_stick_read(&rx, &ry);

        /* 4. Normalize and quantize. */
        st.seq++;
        st.timestamp_us = t0;
        st.buttons = (uint16_t)unify_debounce_state(&s_debounce);
        st.raw_x = rx;
        st.raw_y = ry;
        st.x = unify_axis_normalize(&s_cal_x, rx);
        st.y = unify_axis_normalize(&s_cal_y, ry);
        st.dir = unify_stick_dir8(&s_dir_cfg, st.x, st.y, st.dir);

        const uint32_t cycle_us = (uint32_t)(esp_timer_get_time() - t0);

        /* 5. Publish. */
        taskENTER_CRITICAL(&s_lock);
        s_latest = st;
        s_stats.cycles++;
        if (ticks == 0)
        {
            s_stats.timer_timeouts++;
        }
        else if (ticks > 1)
        {
            s_stats.missed_cycles += ticks - 1;
        }
        if (adc_err != ESP_OK)
        {
            s_stats.adc_errors++;
        }
        if (cycle_us > s_stats.cycle_max_us)
        {
            s_stats.cycle_max_us = cycle_us;
        }
        taskEXIT_CRITICAL(&s_lock);

        esp_task_wdt_reset();
    }
}

/* ------------------------------------------------------------------------- */

esp_err_t hs_input_task_start(void)
{
    if (s_task != NULL)
    {
        ESP_LOGE(TAG, "already started");
        return ESP_ERR_INVALID_STATE;
    }
    if (!unify_debounce_init(&s_debounce, UNIFY_BTN_COUNT, CONFIG_UNIFY_DEBOUNCE_WINDOW))
    {
        ESP_LOGE(TAG, "debounce init failed (check UNIFY_DEBOUNCE_WINDOW)");
        return ESP_ERR_INVALID_ARG;
    }
    ESP_RETURN_ON_ERROR(hs_buttons_init(), TAG, "buttons");
    ESP_RETURN_ON_ERROR(hs_stick_init(), TAG, "stick");

    s_latest = (hs_input_state_t){.dir = UNIFY_DIR_NONE};
    memset(&s_stats, 0, sizeof(s_stats));

    const BaseType_t ok = xTaskCreatePinnedToCore(
        input_task, "input", INPUT_TASK_STACK, NULL, INPUT_TASK_PRIO, &s_task, INPUT_TASK_CORE);
    if (ok != pdPASS)
    {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void hs_input_task_get_latest(hs_input_state_t *out)
{
    taskENTER_CRITICAL(&s_lock);
    *out = s_latest;
    taskEXIT_CRITICAL(&s_lock);
}

void hs_input_task_get_stats(hs_input_stats_t *out, bool reset_max)
{
    taskENTER_CRITICAL(&s_lock);
    *out = s_stats;
    if (reset_max)
    {
        s_stats.cycle_max_us = 0;
    }
    taskEXIT_CRITICAL(&s_lock);
}
