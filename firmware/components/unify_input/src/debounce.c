/**
 * @file debounce.c
 * @brief Shift-register debouncer implementation. See debounce.h.
 */
#include "unify/debounce.h"

#include <string.h>

bool unify_debounce_init(unify_debounce_t *db, uint8_t num_inputs, uint8_t window)
{
    if (db == NULL || num_inputs == 0u || num_inputs > UNIFY_DEBOUNCE_MAX_INPUTS || window == 0u ||
        window > UNIFY_DEBOUNCE_MAX_WINDOW)
    {
        return false;
    }
    memset(db, 0, sizeof(*db));
    db->num_inputs = num_inputs;
    db->window_mask = (uint8_t)((1u << window) - 1u);
    return true;
}

uint32_t unify_debounce_update(unify_debounce_t *db, uint32_t raw_pressed)
{
    uint32_t stable = db->stable;
    const uint8_t mask = db->window_mask;

    for (uint8_t i = 0; i < db->num_inputs; ++i)
    {
        const uint8_t sample = (uint8_t)((raw_pressed >> i) & 1u);
        const uint8_t h = (uint8_t)((db->history[i] << 1) | sample);
        db->history[i] = h;

        if ((h & mask) == mask)
        {
            stable |= (1u << i); /* window full of "pressed" samples */
        }
        else if ((h & mask) == 0u)
        {
            stable &= ~(1u << i); /* window full of "released" samples */
        }
        /* Mixed window: contact is bouncing, keep the previous state. */
    }

    const uint32_t changed = stable ^ db->stable;
    db->stable = stable;
    return changed;
}
