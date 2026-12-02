/**
 * @file hs_buttons.c
 * @brief Handset digital input driver. See hs_buttons.h.
 */
#include "hs_buttons.h"

#include "board.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "soc/gpio_reg.h"
#include "soc/soc.h"
#include "unify/handset_buttons.h"

static const char *TAG = "hs_buttons";

/** Pin for each logical button. Designated initializers keep the table in
 *  sync with unify_button_t; any entry left out stays 0 and fails validation. */
static const gpio_num_t s_pins[UNIFY_BTN_COUNT] = {
    [UNIFY_BTN_STICK_CLICK] = BOARD_PIN_STICK_CLICK,
    [UNIFY_BTN_INDEX_R] = BOARD_PIN_INDEX_R,
    [UNIFY_BTN_INDEX_L] = BOARD_PIN_INDEX_L,
    [UNIFY_BTN_MIDDLE_R] = BOARD_PIN_MIDDLE_R,
    [UNIFY_BTN_MIDDLE_L] = BOARD_PIN_MIDDLE_L,
    [UNIFY_BTN_RING_R] = BOARD_PIN_RING_R,
    [UNIFY_BTN_RING_L] = BOARD_PIN_RING_L,
    [UNIFY_BTN_PINKY_R] = BOARD_PIN_PINKY_R,
    [UNIFY_BTN_PINKY_L] = BOARD_PIN_PINKY_L,
    [UNIFY_BTN_DPAD_UP] = BOARD_PIN_DPAD_UP,
    [UNIFY_BTN_DPAD_DOWN] = BOARD_PIN_DPAD_DOWN,
    [UNIFY_BTN_DPAD_LEFT] = BOARD_PIN_DPAD_LEFT,
    [UNIFY_BTN_DPAD_RIGHT] = BOARD_PIN_DPAD_RIGHT,
    [UNIFY_BTN_MENU] = BOARD_PIN_MENU,
    [UNIFY_BTN_CLUTCH] = BOARD_PIN_CLUTCH,
};

esp_err_t hs_buttons_init(void)
{
    uint64_t mask = 0;

    for (int i = 0; i < UNIFY_BTN_COUNT; ++i)
    {
        const gpio_num_t pin = s_pins[i];
        /* GPIO0 is a boot strapping pin and doubles as "unassigned" here. */
        if (pin == GPIO_NUM_0 || !GPIO_IS_VALID_GPIO(pin))
        {
            ESP_LOGE(TAG, "button %d: invalid or unassigned pin %d", i, (int)pin);
            return ESP_ERR_INVALID_ARG;
        }
        if (mask & (1ULL << pin))
        {
            ESP_LOGE(TAG, "button %d: GPIO%d assigned twice", i, (int)pin);
            return ESP_ERR_INVALID_ARG;
        }
        mask |= 1ULL << pin;
    }

    const gpio_config_t cfg = {
        .pin_bit_mask = mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    const esp_err_t err = gpio_config(&cfg);
    if (err == ESP_OK)
    {
        ESP_LOGI(TAG, "%d buttons configured (active-low, pull-up)", UNIFY_BTN_COUNT);
    }
    return err;
}

uint32_t hs_buttons_sample(void)
{
    /* GPIO_IN_REG holds GPIO0-31, GPIO_IN1_REG holds GPIO32-48 in bits 0-16.
     * Reading the registers directly gives one coherent snapshot of every pin. */
    const uint32_t in0 = REG_READ(GPIO_IN_REG);
    const uint32_t in1 = REG_READ(GPIO_IN1_REG);
    const uint64_t levels = ((uint64_t)in1 << 32) | in0;

    uint32_t pressed = 0;
    for (int i = 0; i < UNIFY_BTN_COUNT; ++i)
    {
        if (((levels >> s_pins[i]) & 1u) == 0u)
        { /* active-low */
            pressed |= 1u << i;
        }
    }
    return pressed;
}
