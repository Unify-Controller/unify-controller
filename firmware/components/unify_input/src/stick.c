/**
 * @file stick.c
 * @brief Thumbstick math implementation. See stick.h.
 */
#include "unify/stick.h"

#include <math.h>
#include <stddef.h>

#define RAD_TO_DEG 57.29577951f

/* ------------------------------------------------------------------------- */

bool unify_axis_cal_valid(const unify_axis_cal_t *cal)
{
    return cal != NULL && cal->raw_min < cal->center && cal->center < cal->raw_max;
}

int16_t unify_axis_normalize(const unify_axis_cal_t *cal, uint16_t raw)
{
    if (!unify_axis_cal_valid(cal))
    {
        return 0;
    }

    /* Work out how far the reading is from center, as a fraction of the
     * travel available on that side, scaled to UNIFY_STICK_MAX. Each side
     * has its own span so an off-center rest point still reaches full scale. */
    int32_t span = 0;  /* raw counts from center to the end stop */
    int32_t delta = 0; /* raw counts from center to this reading */
    int32_t sign = 1;  /* +1 above center, -1 below */

    if (raw >= cal->center)
    {
        span = (int32_t)cal->raw_max - (int32_t)cal->center;
        delta = (int32_t)raw - (int32_t)cal->center;
    }
    else
    {
        span = (int32_t)cal->center - (int32_t)cal->raw_min;
        delta = (int32_t)cal->center - (int32_t)raw;
        sign = -1;
    }

    int32_t out = UNIFY_STICK_MAX; /* past the end stop: clamp to full scale */
    if (delta < span)
    {
        out = (delta * UNIFY_STICK_MAX) / span;
    }
    out *= sign;

    if (cal->invert)
    {
        out = -out;
    }
    return (int16_t)out;
}

/* ------------------------------------------------------------------------- */

void unify_center_reset(unify_center_sampler_t *sampler)
{
    sampler->sum = 0u;
    sampler->raw_min = UINT16_MAX;
    sampler->raw_max = 0u;
    sampler->count = 0u;
}

void unify_center_add(unify_center_sampler_t *sampler, uint16_t raw)
{
    if (sampler->count == UINT16_MAX)
    {
        return;
    }
    sampler->sum += raw;
    sampler->count++;
    if (raw < sampler->raw_min)
    {
        sampler->raw_min = raw;
    }
    if (raw > sampler->raw_max)
    {
        sampler->raw_max = raw;
    }
}

bool unify_center_result(const unify_center_sampler_t *sampler, uint16_t max_spread,
                         uint16_t *center)
{
    if (sampler->count == 0u || (uint16_t)(sampler->raw_max - sampler->raw_min) > max_spread)
    {
        return false;
    }
    /* Rounded mean. */
    *center = (uint16_t)((sampler->sum + sampler->count / 2u) / sampler->count);
    return true;
}

/* ------------------------------------------------------------------------- */

/** Wrap an angle in degrees to (-180, 180]. */
static float wrap180(float a)
{
    while (a > 180.0f)
    {
        a -= 360.0f;
    }
    while (a <= -180.0f)
    {
        a += 360.0f;
    }
    return a;
}

unify_dir8_t unify_stick_dir8(const unify_dir8_cfg_t *cfg, int16_t x, int16_t y, unify_dir8_t prev)
{
    const float fx = (float)x / (float)UNIFY_STICK_MAX;
    const float fy = (float)y / (float)UNIFY_STICK_MAX;
    const float r = sqrtf(fx * fx + fy * fy);

    /* Radial hysteresis: harder to start moving than to keep moving. */
    const float threshold = (prev == UNIFY_DIR_NONE) ? cfg->enter_radius : cfg->exit_radius;
    if (r < threshold)
    {
        return UNIFY_DIR_NONE;
    }

    const float angle = atan2f(fy, fx) * RAD_TO_DEG; /* 0 = East, CCW positive */

    /* Angular hysteresis: stay in the previous sector while close to it. */
    if (prev != UNIFY_DIR_NONE)
    {
        const float off = fabsf(wrap180(angle - (float)prev * 45.0f));
        if (off <= 22.5f + cfg->angle_hyst_deg)
        {
            return prev;
        }
    }

    /* Nearest sector center. Shift to [0, 360) and round to a multiple of 45. */
    float a = angle < 0.0f ? angle + 360.0f : angle;
    int sector = (int)((a + 22.5f) / 45.0f);
    return (unify_dir8_t)(sector & 7);
}

uint8_t unify_dir8_to_wasd(unify_dir8_t dir)
{
    switch (dir)
    {
        case UNIFY_DIR_E:  return UNIFY_WASD_D;
        case UNIFY_DIR_NE: return UNIFY_WASD_W | UNIFY_WASD_D;
        case UNIFY_DIR_N:  return UNIFY_WASD_W;
        case UNIFY_DIR_NW: return UNIFY_WASD_W | UNIFY_WASD_A;
        case UNIFY_DIR_W:  return UNIFY_WASD_A;
        case UNIFY_DIR_SW: return UNIFY_WASD_S | UNIFY_WASD_A;
        case UNIFY_DIR_S:  return UNIFY_WASD_S;
        case UNIFY_DIR_SE: return UNIFY_WASD_S | UNIFY_WASD_D;
        default:           return 0u;
    }
}

const char *unify_dir8_name(unify_dir8_t dir)
{
    static const char *const names[8] = {"E", "NE", "N", "NW", "W", "SW", "S", "SE"};
    return ((unsigned)dir < 8u) ? names[dir] : "-";
}
