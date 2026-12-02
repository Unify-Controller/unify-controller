/**
 * @file stick.h
 * @brief Analog thumbstick math: center calibration, normalization and
 *        8-way direction quantization with hysteresis.
 *
 * Coordinate convention used everywhere in the project:
 *   - Normalized axes are int16_t in [-32767, +32767] (UNIFY_STICK_MAX).
 *   - +X = right, +Y = forward/up. Board code applies any per-axis inversion
 *     needed to get there, so everything downstream sees one convention.
 *
 * Pure C, no hardware access, so every function here is unit tested on a PC.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** Full-scale magnitude of a normalized axis. */
#define UNIFY_STICK_MAX 32767

/* ------------------------------------------------------------------------- */
/* Per-axis calibration                                                       */
/* ------------------------------------------------------------------------- */

/**
 * @brief Calibration of one axis in raw ADC counts.
 *
 * Normalization is piecewise linear on each side of @c center, so a stick
 * that rests off-center still reaches full scale in both directions.
 * Invariant: raw_min < center < raw_max.
 */
typedef struct
{
    uint16_t raw_min; /**< Raw reading at full deflection in the negative direction. */
    uint16_t center;  /**< Raw reading at rest. */
    uint16_t raw_max; /**< Raw reading at full deflection in the positive direction. */
    bool invert;      /**< Swap direction so that the output follows the +X/+Y convention. */
} unify_axis_cal_t;

/** @brief true if @p cal satisfies raw_min < center < raw_max. */
bool unify_axis_cal_valid(const unify_axis_cal_t *cal);

/**
 * @brief Convert a raw reading to a normalized axis value.
 *
 * Readings beyond raw_min/raw_max clamp to full scale. Returns 0 if the
 * calibration is invalid, which keeps a bad calibration from producing motion.
 */
int16_t unify_axis_normalize(const unify_axis_cal_t *cal, uint16_t raw);

/* ------------------------------------------------------------------------- */
/* Rest-position (center) calibration                                         */
/* ------------------------------------------------------------------------- */

/** Collects raw samples to measure an axis's rest (center) position. */
typedef struct
{
    uint32_t sum;     /**< Sum of samples. */
    uint16_t raw_min; /**< Smallest sample seen. */
    uint16_t raw_max; /**< Largest sample seen. */
    uint16_t count;   /**< Samples accumulated. */
} unify_center_sampler_t;

/** @brief Clear a sampler before a new measurement. */
void unify_center_reset(unify_center_sampler_t *sampler);

/** @brief Add one raw sample. Stops counting after 65535 samples. */
void unify_center_add(unify_center_sampler_t *sampler, uint16_t raw);

/**
 * @brief Finish a center measurement.
 *
 * @param sampler     Sampler holding at least one sample.
 * @param max_spread  Largest allowed (raw_max - raw_min). A larger spread means
 *                    the stick moved or the signal is noisy, so the result is
 *                    rejected.
 * @param[out] center Mean of the samples when the measurement is accepted.
 * @return true if accepted.
 */
bool unify_center_result(const unify_center_sampler_t *sampler, uint16_t max_spread,
                         uint16_t *center);

/* ------------------------------------------------------------------------- */
/* 8-way direction quantization                                               */
/* ------------------------------------------------------------------------- */

/**
 * @brief Eight compass directions plus "none".
 *
 * Values 0..7 run counter-clockwise from East in 45 degree steps, so
 * (dir * 45) is the sector's center angle in degrees.
 */
typedef enum
{
    UNIFY_DIR_E = 0,
    UNIFY_DIR_NE,
    UNIFY_DIR_N,
    UNIFY_DIR_NW,
    UNIFY_DIR_W,
    UNIFY_DIR_SW,
    UNIFY_DIR_S,
    UNIFY_DIR_SE,
    UNIFY_DIR_NONE = 0xFF, /**< Stick inside the dead zone. */
} unify_dir8_t;

/**
 * @brief Tuning for unify_stick_dir8().
 *
 * Two kinds of hysteresis stop keys from flickering on and off when the
 * stick sits right on a boundary:
 *  - Radial: a direction activates at @c enter_radius but only releases when
 *    the stick falls below @c exit_radius (exit_radius <= enter_radius).
 *  - Angular: the current sector is kept until the angle leaves it by more
 *    than @c angle_hyst_deg past the 22.5 degree half-width.
 */
typedef struct
{
    float enter_radius;   /**< Fraction of full scale to activate, e.g. 0.60. */
    float exit_radius;    /**< Fraction of full scale to release, e.g. 0.50. */
    float angle_hyst_deg; /**< Extra degrees to hold the current sector, e.g. 4. */
} unify_dir8_cfg_t;

/** Default tuning from the handset specification: a direction turns on at
 *  60% of full push, off below 50%, with 4 degrees of angle hysteresis. */
#define UNIFY_DIR8_CFG_DEFAULT                                                                     \
    ((unify_dir8_cfg_t){.enter_radius = 0.60f, .exit_radius = 0.50f, .angle_hyst_deg = 4.0f})

/**
 * @brief Quantize a normalized stick position to one of eight directions.
 *
 * @param cfg   Tuning parameters.
 * @param x     Normalized X (+ = right).
 * @param y     Normalized Y (+ = forward).
 * @param prev  Result of the previous call (UNIFY_DIR_NONE initially). Used for hysteresis.
 * @return The new direction, or UNIFY_DIR_NONE inside the dead zone.
 */
unify_dir8_t unify_stick_dir8(const unify_dir8_cfg_t *cfg, int16_t x, int16_t y, unify_dir8_t prev);

/** Bit flags for the WASD keys a direction corresponds to. */
enum
{
    UNIFY_WASD_W = 1u << 0,
    UNIFY_WASD_A = 1u << 1,
    UNIFY_WASD_S = 1u << 2,
    UNIFY_WASD_D = 1u << 3,
};

/** @brief WASD key flags for a direction (0 for UNIFY_DIR_NONE). */
uint8_t unify_dir8_to_wasd(unify_dir8_t dir);

/** @brief Short printable name ("N", "NE", ..., "-") for logs and telemetry. */
const char *unify_dir8_name(unify_dir8_t dir);

#ifdef __cplusplus
}
#endif
