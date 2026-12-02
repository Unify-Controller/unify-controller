/**
 * @file hs_telemetry.c
 * @brief Console telemetry task. See hs_telemetry.h.
 *
 * One low-priority task wakes up CONFIG_UNIFY_TELEMETRY_RATE_HZ times per
 * second, copies the latest input state, and prints it. The two output
 * formats share the same loop; only the print functions differ:
 *
 *   print_inputs()  - called every period
 *   print_health()  - called once per second
 */
#include "hs_telemetry.h"

#include <inttypes.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hs_input_task.h"
#include "sdkconfig.h"
#include "unify/handset_buttons.h"

#if CONFIG_UNIFY_TELEMETRY_ENABLE

#define TELEMETRY_TASK_STACK 3072
#define TELEMETRY_TASK_PRIO  2 /* well below the input task */
#define TELEMETRY_TASK_CORE  0

#if CONFIG_UNIFY_TELEMETRY_READABLE
/* ========================================================================== */
/* Readable format: one line per change                                       */
/* ========================================================================== */

/* Human-readable name for each button, indexed by unify_button_t. Designated
 * initializers ([INDEX] = value) keep this correct even if the enum is
 * reordered. */
static const char *const k_button_names[UNIFY_BTN_COUNT] = {
    [UNIFY_BTN_STICK_CLICK] = "Stick Click",
    [UNIFY_BTN_INDEX_R] = "Index R",
    [UNIFY_BTN_INDEX_L] = "Index L",
    [UNIFY_BTN_MIDDLE_R] = "Middle R",
    [UNIFY_BTN_MIDDLE_L] = "Middle L",
    [UNIFY_BTN_RING_R] = "Ring R",
    [UNIFY_BTN_RING_L] = "Ring L",
    [UNIFY_BTN_PINKY_R] = "Pinky R",
    [UNIFY_BTN_PINKY_L] = "Pinky L",
    [UNIFY_BTN_DPAD_UP] = "D-Pad Up",
    [UNIFY_BTN_DPAD_DOWN] = "D-Pad Down",
    [UNIFY_BTN_DPAD_LEFT] = "D-Pad Left",
    [UNIFY_BTN_DPAD_RIGHT] = "D-Pad Right",
    [UNIFY_BTN_MENU] = "Menu",
    [UNIFY_BTN_CLUTCH] = "Clutch",
};

/**
 * Name of a stick direction in player terms ("Up-Right", "centered", ...).
 * The table index is unify_dir8_t: E = 0, then counter-clockwise.
 */
static const char *stick_dir_name(unify_dir8_t dir)
{
    static const char *const names[8] = {
        "Right", "Up-Right", "Up", "Up-Left", "Left", "Down-Left", "Down", "Down-Right"};
    if ((unsigned)dir < 8u)
    {
        return names[dir];
    }
    return "centered";
}

/* What was printed last time, so we only print changes. */
static uint16_t s_prev_buttons = 0;
static unify_dir8_t s_prev_dir = UNIFY_DIR_NONE;

/**
 * Print one line per button that changed and one line if the stick's
 * direction changed. Prints nothing while the inputs are steady.
 */
static void print_inputs(const hs_input_state_t *s)
{
    /* XOR gives a 1 for every button whose state flipped since last time. */
    const uint16_t changed = (uint16_t)(s->buttons ^ s_prev_buttons);

    for (int i = 0; i < UNIFY_BTN_COUNT; i++)
    {
        if (changed & UNIFY_BTN_BIT(i))
        {
            const bool pressed = (s->buttons & UNIFY_BTN_BIT(i)) != 0;
            printf("%s %s\n", k_button_names[i], pressed ? "pressed" : "released");
        }
    }
    s_prev_buttons = s->buttons;

    if (s->dir != s_prev_dir)
    {
        printf("Stick %s\n", stick_dir_name(s->dir));
        s_prev_dir = s->dir;
    }
}

/** Print a warning if the input pipeline had problems; stay quiet when healthy. */
static void print_health(const hs_input_stats_t *st)
{
    if (st->missed_cycles || st->timer_timeouts || st->adc_errors)
    {
        printf("WARNING: input timing problem in the last second "
               "(missed %" PRIu32 ", timeouts %" PRIu32 ", ADC errors %" PRIu32 ")\n",
               st->missed_cycles,
               st->timer_timeouts,
               st->adc_errors);
    }
}

/** Print the startup banner, plus a warning if stick calibration failed. */
static void print_startup(const hs_input_stats_t *st)
{
    printf("Ready. Press buttons or move the stick.\n");
    if (!st->stick_calibrated)
    {
        printf("WARNING: stick calibration failed\n");
    }
}

#else /* CONFIG_UNIFY_TELEMETRY_CSV */
/* ========================================================================== */
/* CSV format: full state every period (see hs_telemetry.h for the fields)    */
/* ========================================================================== */

/** Print one $IN line with the full input state. */
static void print_inputs(const hs_input_state_t *s)
{
    printf("$IN,%" PRIu32 ",%" PRId64 ",%04x,%u,%u,%d,%d,%s\n",
           s->seq,
           s->timestamp_us / 1000,
           s->buttons,
           s->raw_x,
           s->raw_y,
           s->x,
           s->y,
           unify_dir8_name(s->dir));
}

/** Print one $ST line with the health counters. */
static void print_health(const hs_input_stats_t *st)
{
    printf("$ST,%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%" PRIu32 ",%d\n",
           st->cycles,
           st->missed_cycles,
           st->timer_timeouts,
           st->adc_errors,
           st->cycle_max_us,
           st->stick_calibrated ? 1 : 0);
}

/** Nothing to print at startup in CSV mode. */
static void print_startup(const hs_input_stats_t *st)
{
    (void)st; /* the CSV stream reports calibration in every $ST line */
}

#endif /* telemetry format */

/* ========================================================================== */
/* The task: same loop for both formats                                       */
/* ========================================================================== */

/**
 * Telemetry task: print the inputs every period and the health once a second.
 *
 * @param arg  Unused (required by the FreeRTOS task signature).
 */
static void telemetry_task(void *arg)
{
    (void)arg;
    const TickType_t period = pdMS_TO_TICKS(1000 / CONFIG_UNIFY_TELEMETRY_RATE_HZ);
    uint32_t count = 0;

    hs_input_stats_t stats;
    hs_input_task_get_stats(&stats, true);
    print_startup(&stats);

    TickType_t wake = xTaskGetTickCount();
    for (;;)
    {
        hs_input_state_t state;
        hs_input_task_get_latest(&state);
        print_inputs(&state);

        /* RATE_HZ periods = one second. */
        count++;
        if (count >= CONFIG_UNIFY_TELEMETRY_RATE_HZ)
        {
            count = 0;
            hs_input_task_get_stats(&stats, true);
            print_health(&stats);
        }

        /* Sleep until the next period. DelayUntil (not Delay) keeps the rate
         * steady even though printing takes a variable amount of time. */
        vTaskDelayUntil(&wake, period);
    }
}

esp_err_t hs_telemetry_start(void)
{
    const BaseType_t ok = xTaskCreatePinnedToCore(telemetry_task,
                                                  "telemetry",
                                                  TELEMETRY_TASK_STACK,
                                                  NULL,
                                                  TELEMETRY_TASK_PRIO,
                                                  NULL,
                                                  TELEMETRY_TASK_CORE);
    if (ok != pdPASS)
    {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

#else /* telemetry disabled in menuconfig */

esp_err_t hs_telemetry_start(void)
{
    return ESP_OK;
}

#endif
