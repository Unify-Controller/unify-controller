/**
 * @file debounce.h
 * @brief Shift-register debouncer for up to 32 digital inputs.
 *
 * Each input keeps a history of its last N samples (N = window, 1..8). The
 * debounced state only changes when all N samples agree, so a press or release
 * is reported exactly N sample periods after the contact settles. At a 1 kHz
 * sample rate and N = 8, worst-case added latency is 8 ms, and any bounce
 * burst shorter than 8 ms is rejected.
 *
 * The module is pure C with no hardware access: the caller samples the pins,
 * converts them to "1 = pressed" bits and calls unify_debounce_update() at a
 * fixed rate.
 *
 * Thread safety: none. Call from a single task (the input task).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** Maximum inputs one debouncer instance can track. */
#define UNIFY_DEBOUNCE_MAX_INPUTS 32u
/** Largest supported window (samples that must agree). */
#define UNIFY_DEBOUNCE_MAX_WINDOW 8u

/** Debouncer state. Don't change the fields directly; set it up with
 *  unify_debounce_init() and use the functions below. */
typedef struct
{
    uint8_t history[UNIFY_DEBOUNCE_MAX_INPUTS]; /**< Last 8 readings per input; bit 0 = newest. */
    uint32_t stable;                            /**< Debounced state, bit = 1 when pressed. */
    uint8_t window_mask;                        /**< (1 << window) - 1. */
    uint8_t num_inputs;                         /**< Inputs in use (bits 0..num_inputs-1). */
} unify_debounce_t;

/**
 * @brief Initialize a debouncer with every input released.
 *
 * @param db          Debouncer to initialize.
 * @param num_inputs  Inputs to track, 1..UNIFY_DEBOUNCE_MAX_INPUTS.
 * @param window      Consecutive agreeing samples required, 1..UNIFY_DEBOUNCE_MAX_WINDOW.
 * @return true on success, false if an argument is out of range (db is untouched).
 */
bool unify_debounce_init(unify_debounce_t *db, uint8_t num_inputs, uint8_t window);

/**
 * @brief Feed one sample of every input.
 *
 * @param db           Initialized debouncer.
 * @param raw_pressed  Raw sample, bit i = 1 when input i currently reads pressed.
 *                     Bits at or above num_inputs are ignored.
 * @return Bitmask of inputs whose debounced state changed on this sample.
 */
uint32_t unify_debounce_update(unify_debounce_t *db, uint32_t raw_pressed);

/** @brief Current debounced state, bit i = 1 when input i is pressed. */
static inline uint32_t unify_debounce_state(const unify_debounce_t *db)
{
    return db->stable;
}

#ifdef __cplusplus
}
#endif
