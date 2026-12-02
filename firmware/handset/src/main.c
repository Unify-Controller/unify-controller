/**
 * @file main.c
 * @brief Unify Controller handset firmware entry point.
 *
 * Milestone 1: read and debounce all 15 digital inputs and the thumbstick at
 * 1 kHz, and stream the result on the console for bench validation.
 * Next milestones: USB HID keyboard/mouse output (standalone game test),
 * then ESP-NOW transmission to the dongle.
 */
#include "esp_app_desc.h"
#include "esp_log.h"
#include "hs_input_task.h"
#include "hs_telemetry.h"

static const char *TAG = "main";

/**
 * ESP-IDF entry point (ESP-IDF calls this after boot instead of main()).
 *
 * Prints the firmware version, then starts the input and telemetry tasks.
 * Any startup error stops the program with a clear message on the console.
 */
void app_main(void)
{
    const esp_app_desc_t *app = esp_app_get_description();
    ESP_LOGI(TAG,
             "Unify handset %s (IDF %s, built %s %s)",
             app->version,
             app->idf_ver,
             app->date,
             app->time);

    ESP_ERROR_CHECK(hs_input_task_start());
    ESP_ERROR_CHECK(hs_telemetry_start());
    /* app_main returns; the input and telemetry tasks keep running. */
}
