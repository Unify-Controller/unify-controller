/**
 * @file test_main.c
 * @brief Host unit tests for the shared input logic (debounce, stick math).
 *
 * Run on a PC:  pio test -e native
 */
#include <unity.h>

#include "unify/debounce.h"
#include "unify/handset_buttons.h"
#include "unify/stick.h"

/*
 * Each test below is named test_<module>_<expected behavior>, so the name is
 * its description. Comments inside a test explain any non-obvious numbers.
 */

/** Runs before every test (required by Unity). Nothing to set up. */
void setUp(void)
{
}

/** Runs after every test (required by Unity). Nothing to clean up. */
void tearDown(void)
{
}

/* ------------------------------------------------------------------------- */
/* Debounce                                                                   */
/* ------------------------------------------------------------------------- */

static void test_debounce_rejects_bad_args(void)
{
    unify_debounce_t db;
    TEST_ASSERT_FALSE(unify_debounce_init(&db, 0, 8));
    TEST_ASSERT_FALSE(unify_debounce_init(&db, 33, 8));
    TEST_ASSERT_FALSE(unify_debounce_init(&db, 4, 0));
    TEST_ASSERT_FALSE(unify_debounce_init(&db, 4, 9));
    TEST_ASSERT_FALSE(unify_debounce_init(NULL, 4, 8));
}

static void test_debounce_press_after_exactly_window_samples(void)
{
    unify_debounce_t db;
    TEST_ASSERT_TRUE(unify_debounce_init(&db, 4, 8));

    for (int i = 0; i < 7; ++i)
    {
        TEST_ASSERT_EQUAL_UINT32(0, unify_debounce_update(&db, 0x1));
        TEST_ASSERT_EQUAL_UINT32(0, unify_debounce_state(&db));
    }
    TEST_ASSERT_EQUAL_UINT32(0x1, unify_debounce_update(&db, 0x1)); /* 8th sample */
    TEST_ASSERT_EQUAL_UINT32(0x1, unify_debounce_state(&db));

    for (int i = 0; i < 7; ++i)
    {
        TEST_ASSERT_EQUAL_UINT32(0, unify_debounce_update(&db, 0x0));
        TEST_ASSERT_EQUAL_UINT32(0x1, unify_debounce_state(&db));
    }
    TEST_ASSERT_EQUAL_UINT32(0x1, unify_debounce_update(&db, 0x0));
    TEST_ASSERT_EQUAL_UINT32(0, unify_debounce_state(&db));
}

static void test_debounce_ignores_bounce(void)
{
    unify_debounce_t db;
    TEST_ASSERT_TRUE(unify_debounce_init(&db, 1, 8));
    /* Alternating contact bounce never yields 8 agreeing samples. */
    for (int i = 0; i < 100; ++i)
    {
        unify_debounce_update(&db, (uint32_t)(i & 1));
        TEST_ASSERT_EQUAL_UINT32(0, unify_debounce_state(&db));
    }
}

static void test_debounce_bounce_then_settle(void)
{
    unify_debounce_t db;
    TEST_ASSERT_TRUE(unify_debounce_init(&db, 1, 4));
    /* Contact settles pressed from index 5 on; only 3 agreeing samples so far. */
    const uint32_t seq[] = {1, 0, 1, 1, 0, 1, 1, 1};
    for (unsigned i = 0; i < sizeof(seq) / sizeof(seq[0]); ++i)
    {
        unify_debounce_update(&db, seq[i]);
        TEST_ASSERT_EQUAL_UINT32(0, unify_debounce_state(&db));
    }
    unify_debounce_update(&db, 1); /* 4th consecutive pressed sample */
    TEST_ASSERT_EQUAL_UINT32(1, unify_debounce_state(&db));
}

static void test_debounce_independent_inputs(void)
{
    unify_debounce_t db;
    TEST_ASSERT_TRUE(unify_debounce_init(&db, UNIFY_BTN_COUNT, 2));
    const uint32_t a = UNIFY_BTN_BIT(UNIFY_BTN_INDEX_R);
    const uint32_t b = UNIFY_BTN_BIT(UNIFY_BTN_CLUTCH);
    unify_debounce_update(&db, a | b);
    unify_debounce_update(&db, a | b);
    TEST_ASSERT_EQUAL_UINT32(a | b, unify_debounce_state(&db));
    unify_debounce_update(&db, a);
    unify_debounce_update(&db, a);
    TEST_ASSERT_EQUAL_UINT32(a, unify_debounce_state(&db));
}

static void test_debounce_ignores_bits_above_num_inputs(void)
{
    unify_debounce_t db;
    TEST_ASSERT_TRUE(unify_debounce_init(&db, 3, 1));
    unify_debounce_update(&db, 0xFFFFFFFFu);
    TEST_ASSERT_EQUAL_UINT32(0x7u, unify_debounce_state(&db));
}

/* ------------------------------------------------------------------------- */
/* Axis normalization and center calibration                                  */
/* ------------------------------------------------------------------------- */

static const unify_axis_cal_t k_cal = {.raw_min = 100, .center = 2000, .raw_max = 4000};

static void test_axis_endpoints_and_center(void)
{
    TEST_ASSERT_EQUAL_INT16(0, unify_axis_normalize(&k_cal, 2000));
    TEST_ASSERT_EQUAL_INT16(UNIFY_STICK_MAX, unify_axis_normalize(&k_cal, 4000));
    TEST_ASSERT_EQUAL_INT16(-UNIFY_STICK_MAX, unify_axis_normalize(&k_cal, 100));
}

static void test_axis_clamps_beyond_limits(void)
{
    TEST_ASSERT_EQUAL_INT16(UNIFY_STICK_MAX, unify_axis_normalize(&k_cal, 4095));
    TEST_ASSERT_EQUAL_INT16(-UNIFY_STICK_MAX, unify_axis_normalize(&k_cal, 0));
}

static void test_axis_asymmetric_spans(void)
{
    /* Positive side spans 2000 counts, negative side 1900: halfway on each
     * side must map to half scale even though the rest point is off-center. */
    TEST_ASSERT_INT16_WITHIN(2, UNIFY_STICK_MAX / 2, unify_axis_normalize(&k_cal, 3000));
    TEST_ASSERT_INT16_WITHIN(2, -UNIFY_STICK_MAX / 2, unify_axis_normalize(&k_cal, 1050));
}

static void test_axis_invert(void)
{
    unify_axis_cal_t c = k_cal;
    c.invert = true;
    TEST_ASSERT_EQUAL_INT16(-UNIFY_STICK_MAX, unify_axis_normalize(&c, 4000));
}

static void test_axis_invalid_cal_gives_zero(void)
{
    const unify_axis_cal_t bad = {.raw_min = 3000, .center = 2000, .raw_max = 4000};
    TEST_ASSERT_FALSE(unify_axis_cal_valid(&bad));
    TEST_ASSERT_EQUAL_INT16(0, unify_axis_normalize(&bad, 4000));
}

static void test_center_accepts_quiet_signal(void)
{
    unify_center_sampler_t sampler;
    unify_center_reset(&sampler);
    for (int i = 0; i < 64; ++i)
    {
        unify_center_add(&sampler, (uint16_t)(2040 + (i % 5))); /* 2040..2044 */
    }
    uint16_t c = 0;
    TEST_ASSERT_TRUE(unify_center_result(&sampler, 80, &c));
    TEST_ASSERT_UINT16_WITHIN(1, 2042, c);
}

static void test_center_rejects_moving_stick(void)
{
    unify_center_sampler_t sampler;
    unify_center_reset(&sampler);
    unify_center_add(&sampler, 2000);
    unify_center_add(&sampler, 2500);
    uint16_t c = 0;
    TEST_ASSERT_FALSE(unify_center_result(&sampler, 80, &c));
}

static void test_center_rejects_empty(void)
{
    unify_center_sampler_t sampler;
    unify_center_reset(&sampler);
    uint16_t c = 0;
    TEST_ASSERT_FALSE(unify_center_result(&sampler, 80, &c));
}

/* ------------------------------------------------------------------------- */
/* 8-way quantization                                                         */
/* ------------------------------------------------------------------------- */

#define FULL UNIFY_STICK_MAX
#define DIAG 23170 /* FULL * cos(45 deg) */

static const unify_dir8_cfg_t k_dir = {
    .enter_radius = 0.60f, .exit_radius = 0.50f, .angle_hyst_deg = 4.0f};

static void test_dir8_cardinals_and_diagonals(void)
{
    TEST_ASSERT_EQUAL(UNIFY_DIR_N, unify_stick_dir8(&k_dir, 0, FULL, UNIFY_DIR_NONE));
    TEST_ASSERT_EQUAL(UNIFY_DIR_S, unify_stick_dir8(&k_dir, 0, -FULL, UNIFY_DIR_NONE));
    TEST_ASSERT_EQUAL(UNIFY_DIR_E, unify_stick_dir8(&k_dir, FULL, 0, UNIFY_DIR_NONE));
    TEST_ASSERT_EQUAL(UNIFY_DIR_W, unify_stick_dir8(&k_dir, -FULL, 0, UNIFY_DIR_NONE));
    TEST_ASSERT_EQUAL(UNIFY_DIR_NE, unify_stick_dir8(&k_dir, DIAG, DIAG, UNIFY_DIR_NONE));
    TEST_ASSERT_EQUAL(UNIFY_DIR_NW, unify_stick_dir8(&k_dir, -DIAG, DIAG, UNIFY_DIR_NONE));
    TEST_ASSERT_EQUAL(UNIFY_DIR_SW, unify_stick_dir8(&k_dir, -DIAG, -DIAG, UNIFY_DIR_NONE));
    TEST_ASSERT_EQUAL(UNIFY_DIR_SE, unify_stick_dir8(&k_dir, DIAG, -DIAG, UNIFY_DIR_NONE));
}

static void test_dir8_dead_zone_and_radial_hysteresis(void)
{
    const int16_t r55 = (int16_t)(0.55f * FULL);
    /* 55 % is below the 60 % entry threshold from rest... */
    TEST_ASSERT_EQUAL(UNIFY_DIR_NONE, unify_stick_dir8(&k_dir, 0, r55, UNIFY_DIR_NONE));
    /* ...but above the 50 % exit threshold once moving. */
    TEST_ASSERT_EQUAL(UNIFY_DIR_N, unify_stick_dir8(&k_dir, 0, r55, UNIFY_DIR_N));
    /* Below 50 % always releases. */
    TEST_ASSERT_EQUAL(UNIFY_DIR_NONE,
                      unify_stick_dir8(&k_dir, 0, (int16_t)(0.45f * FULL), UNIFY_DIR_N));
    TEST_ASSERT_EQUAL(UNIFY_DIR_NONE, unify_stick_dir8(&k_dir, 0, 0, UNIFY_DIR_N));
}

static void test_dir8_angular_hysteresis(void)
{
    /* 25 degrees from East: past the 22.5 degree boundary, inside 22.5 + 4. */
    const int16_t x = 29697; /* FULL * cos(25) */
    const int16_t y = 13848; /* FULL * sin(25) */
    TEST_ASSERT_EQUAL(UNIFY_DIR_NE, unify_stick_dir8(&k_dir, x, y, UNIFY_DIR_NONE));
    TEST_ASSERT_EQUAL(UNIFY_DIR_E, unify_stick_dir8(&k_dir, x, y, UNIFY_DIR_E));
    /* 30 degrees is past the hysteresis band, so it switches. */
    TEST_ASSERT_EQUAL(UNIFY_DIR_NE, unify_stick_dir8(&k_dir, 28377, 16384, UNIFY_DIR_E));
}

static void test_dir8_wraparound_west(void)
{
    /* Just either side of 180 degrees both map to West. */
    TEST_ASSERT_EQUAL(UNIFY_DIR_W, unify_stick_dir8(&k_dir, -FULL, 100, UNIFY_DIR_NONE));
    TEST_ASSERT_EQUAL(UNIFY_DIR_W, unify_stick_dir8(&k_dir, -FULL, -100, UNIFY_DIR_NONE));
}

static void test_dir8_to_wasd(void)
{
    TEST_ASSERT_EQUAL_UINT8(UNIFY_WASD_W, unify_dir8_to_wasd(UNIFY_DIR_N));
    TEST_ASSERT_EQUAL_UINT8(UNIFY_WASD_W | UNIFY_WASD_D, unify_dir8_to_wasd(UNIFY_DIR_NE));
    TEST_ASSERT_EQUAL_UINT8(UNIFY_WASD_S | UNIFY_WASD_A, unify_dir8_to_wasd(UNIFY_DIR_SW));
    TEST_ASSERT_EQUAL_UINT8(0, unify_dir8_to_wasd(UNIFY_DIR_NONE));
    TEST_ASSERT_EQUAL_STRING("-", unify_dir8_name(UNIFY_DIR_NONE));
    TEST_ASSERT_EQUAL_STRING("NW", unify_dir8_name(UNIFY_DIR_NW));
}

/* ------------------------------------------------------------------------- */

/** Test runner: add every new test here with RUN_TEST(). */
int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_debounce_rejects_bad_args);
    RUN_TEST(test_debounce_press_after_exactly_window_samples);
    RUN_TEST(test_debounce_ignores_bounce);
    RUN_TEST(test_debounce_bounce_then_settle);
    RUN_TEST(test_debounce_independent_inputs);
    RUN_TEST(test_debounce_ignores_bits_above_num_inputs);
    RUN_TEST(test_axis_endpoints_and_center);
    RUN_TEST(test_axis_clamps_beyond_limits);
    RUN_TEST(test_axis_asymmetric_spans);
    RUN_TEST(test_axis_invert);
    RUN_TEST(test_axis_invalid_cal_gives_zero);
    RUN_TEST(test_center_accepts_quiet_signal);
    RUN_TEST(test_center_rejects_moving_stick);
    RUN_TEST(test_center_rejects_empty);
    RUN_TEST(test_dir8_cardinals_and_diagonals);
    RUN_TEST(test_dir8_dead_zone_and_radial_hysteresis);
    RUN_TEST(test_dir8_angular_hysteresis);
    RUN_TEST(test_dir8_wraparound_west);
    RUN_TEST(test_dir8_to_wasd);
    return UNITY_END();
}
