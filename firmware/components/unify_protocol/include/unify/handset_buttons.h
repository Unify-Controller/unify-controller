/**
 * @file handset_buttons.h
 * @brief The official bit number of every button on the handset.
 *
 * Every device must agree on this numbering: the handset packs its button
 * states into one number using these bits, and the dongle reads them back
 * the same way. Names describe the *physical* button, never a game action;
 * the dongle's per-game profiles decide what each button does.
 *
 * @warning Never renumber an existing button. A dongle built with the old
 *          numbering would read the wrong buttons. Add new buttons at the
 *          end and increase the protocol version number.
 */
#pragma once

#include <assert.h> /* static_assert: works in both C11 and C++ */
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** Bit index of each handset digital input within the button bitmask. */
typedef enum
{
    UNIFY_BTN_STICK_CLICK = 0, /**< Thumbstick push (L3). */
    UNIFY_BTN_INDEX_R = 1,     /**< Rear spine, index finger, right. */
    UNIFY_BTN_INDEX_L = 2,     /**< Rear spine, index finger, left. */
    UNIFY_BTN_MIDDLE_R = 3,    /**< Rear spine, middle finger, right. */
    UNIFY_BTN_MIDDLE_L = 4,    /**< Rear spine, middle finger, left. */
    UNIFY_BTN_RING_R = 5,      /**< Rear spine, ring finger, right. */
    UNIFY_BTN_RING_L = 6,      /**< Rear spine, ring finger, left. */
    UNIFY_BTN_PINKY_R = 7,     /**< Rear spine, pinky finger, right. */
    UNIFY_BTN_PINKY_L = 8,     /**< Rear spine, pinky finger, left. */
    UNIFY_BTN_DPAD_UP = 9,     /**< Front D-pad up. */
    UNIFY_BTN_DPAD_DOWN = 10,  /**< Front D-pad down. */
    UNIFY_BTN_DPAD_LEFT = 11,  /**< Front D-pad left. */
    UNIFY_BTN_DPAD_RIGHT = 12, /**< Front D-pad right. */
    UNIFY_BTN_MENU = 13,       /**< Front system button: menu / pause. */
    UNIFY_BTN_CLUTCH = 14,     /**< Front system button: head-look clutch. */
    UNIFY_BTN_COUNT            /**< Number of defined inputs (not a button). */
} unify_button_t;

/** Convert a button index to its bitmask value. */
#define UNIFY_BTN_BIT(btn) ((uint16_t)(1u << (unsigned)(btn)))

/* Compile-time check: every button needs its own bit in a 16-bit mask. */
static_assert(UNIFY_BTN_COUNT <= 16, "button mask must fit in uint16_t");

#ifdef __cplusplus
}
#endif
