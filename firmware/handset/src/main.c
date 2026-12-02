/**
 * @file main.c
 * @brief Unify Controller handset firmware entry point.
 *
 * Today: reads all 15 buttons and the joystick 1000 times a second and
 * prints them on the serial monitor for testing.
 * Next: act as a USB keyboard/mouse (USB HID) so it can be tested in a game
 * on its own, then send inputs to the dongle by radio (ESP-NOW).
 * See docs/handset/FIRMWARE_DESIGN.md for the full plan.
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
