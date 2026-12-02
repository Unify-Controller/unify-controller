/**
 * @file hs_stick.c
 * @brief Handset thumbstick driver. See hs_stick.h.
 */
#include "hs_stick.h"

#include "board.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "sdkconfig.h"

static const char *TAG = "hs_stick";

static adc_oneshot_unit_handle_t s_adc;
static uint16_t s_last_x = BOARD_STICK_RAW_CENTER;
static uint16_t s_last_y = BOARD_STICK_RAW_CENTER;

esp_err_t hs_stick_init(void)
{
    const adc_oneshot_unit_init_cfg_t unit_cfg = {
        .unit_id = BOARD_STICK_ADC_UNIT,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&unit_cfg, &s_adc), TAG, "ADC unit");

    const adc_oneshot_chan_cfg_t chan_cfg = {
        .atten = BOARD_STICK_ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_12,
    };
    ESP_RETURN_ON_ERROR(
        adc_oneshot_config_channel(s_adc, BOARD_STICK_X_CHANNEL, &chan_cfg), TAG, "X channel");
    ESP_RETURN_ON_ERROR(
        adc_oneshot_config_channel(s_adc, BOARD_STICK_Y_CHANNEL, &chan_cfg), TAG, "Y channel");
    return ESP_OK;
}

/** Average CONFIG_UNIFY_ADC_OVERSAMPLE conversions of one channel. */
static esp_err_t read_avg(adc_channel_t ch, uint16_t *out)
{
    int32_t sum = 0;
    for (int i = 0; i < CONFIG_UNIFY_ADC_OVERSAMPLE; ++i)
    {
        int v = 0;
        const esp_err_t err = adc_oneshot_read(s_adc, ch, &v);
        if (err != ESP_OK)
        {
            return err;
        }
        sum += v;
    }
    *out = (uint16_t)((sum + CONFIG_UNIFY_ADC_OVERSAMPLE / 2) / CONFIG_UNIFY_ADC_OVERSAMPLE);
    return ESP_OK;
}

esp_err_t hs_stick_read(uint16_t *raw_x, uint16_t *raw_y)
{
    uint16_t x;
    uint16_t y;
    esp_err_t err = read_avg(BOARD_STICK_X_CHANNEL, &x);
    if (err == ESP_OK)
    {
        err = read_avg(BOARD_STICK_Y_CHANNEL, &y);
    }
    if (err == ESP_OK)
    {
        s_last_x = x;
        s_last_y = y;
    }
    *raw_x = s_last_x;
    *raw_y = s_last_y;
    return err;
}
