/**
 * @file board.h
 * @brief Pin map and electrical constants for the handset prototype on an
 *        ESP32-S3-DevKitC-1U-N8R8.
 *
 * Pin choices come from the handset specification (section 4.2). Rules:
 *  - Thumbstick on ADC1 only: ADC2 is shared with the Wi-Fi/ESP-NOW radio.
 *  - Strapping pins GPIO0, GPIO45, GPIO46 unused. The chip reads them at
 *    power-on to choose how to boot, so a held button could stop it starting.
 *    (GPIO3 is also a strapping pin, but only if one-time factory settings
 *    called eFuses have been burned to change the debug interface. They
 *    aren't on this board, so GPIO3 is safe for the stick click.)
 *  - GPIO19/20 (native USB D-/D+) and GPIO43/44 (UART0 console) are unused.
 *  - GPIO35-37 are used by the module's octal PSRAM and are unused.
 *
 * Board-revision note: on DevKitC-1 v1.0 the on-board RGB LED data line is
 * GPIO48 (moved to GPIO38 on v1.1). On a v1.0 board the clutch button shares
 * that line; it still reads correctly, but the LED may flicker when pressed.
 *
 * All buttons are active-low: GPIO -> switch -> GND, internal pull-up enabled.
 */
#pragma once

#include "hal/adc_types.h"
#include "soc/gpio_num.h"

/* ---- Thumbstick (analog, ADC1) ------------------------------------------ */
#define BOARD_STICK_ADC_UNIT  ADC_UNIT_1
#define BOARD_STICK_X_CHANNEL ADC_CHANNEL_0 /**< GPIO1 */
#define BOARD_STICK_Y_CHANNEL ADC_CHANNEL_1 /**< GPIO2 */
/** 12 dB attenuation sets the ADC's input range to ~0-3.1 V. Anything higher
 *  reads as the maximum (4095). */
#define BOARD_STICK_ADC_ATTEN ADC_ATTEN_DB_12

/** Invert flags so that normalized +X = right and +Y = forward.
 *  Confirm on the bench with the telemetry stream and flip if needed. */
#define BOARD_STICK_X_INVERT true /* bench-confirmed: left/right were mirrored */
#define BOARD_STICK_Y_INVERT false

/** Default travel limits in raw counts (12-bit). Slightly inside the rails so
 *  full scale is reachable even though the pots never quite touch 0 V / 3.3 V
 *  and the ADC tops out near 3.1 V. Replace with measured values later. */
#define BOARD_STICK_RAW_MIN 60u
#define BOARD_STICK_RAW_MAX 4035u
/** Fallback rest position if boot calibration fails (mid-scale). */
#define BOARD_STICK_RAW_CENTER 2048u

/* ---- Digital inputs (active-low) ---------------------------------------- */
#define BOARD_PIN_STICK_CLICK GPIO_NUM_3
#define BOARD_PIN_INDEX_R     GPIO_NUM_4
#define BOARD_PIN_INDEX_L     GPIO_NUM_5
#define BOARD_PIN_MIDDLE_R    GPIO_NUM_6
#define BOARD_PIN_MIDDLE_L    GPIO_NUM_7
#define BOARD_PIN_RING_R      GPIO_NUM_8
#define BOARD_PIN_RING_L      GPIO_NUM_9
#define BOARD_PIN_PINKY_R     GPIO_NUM_10
#define BOARD_PIN_PINKY_L     GPIO_NUM_11
#define BOARD_PIN_DPAD_UP     GPIO_NUM_12
#define BOARD_PIN_DPAD_DOWN   GPIO_NUM_13
#define BOARD_PIN_DPAD_LEFT   GPIO_NUM_14
#define BOARD_PIN_DPAD_RIGHT  GPIO_NUM_21
#define BOARD_PIN_MENU        GPIO_NUM_47
#define BOARD_PIN_CLUTCH      GPIO_NUM_48
