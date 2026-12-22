#include "tests.h"

static void test_wrap_frequency_inside_band(void)
{
    TEST_ASSERT_EQUAL_UINT16(10390, WrapFrequency(10390, 8790, 10800));
}

static void test_wrap_frequency_above_band_continues_at_bottom(void)
{
    TEST_ASSERT_EQUAL_UINT16(8800, WrapFrequency(10810, 8790, 10800));
}

static void test_wrap_frequency_below_band_continues_at_top(void)
{
    TEST_ASSERT_EQUAL_UINT16(10790, WrapFrequency(8780, 8790, 10800));
}

static void test_wrap_frequency_zero_preset_lands_in_band(void)
{
    uint16_t f = WrapFrequency(0, 8790, 10800);
    TEST_ASSERT_TRUE(f >= 8790 && f <= 10800);

    f = WrapFrequency(0, 150, 279);
    TEST_ASSERT_TRUE(f >= 150 && f <= 279);
}

static void test_wrap_frequency_negative_step_below_zero(void)
{
    // currentFrequency - step can become negative on long wave
    uint16_t f = WrapFrequency(150 - 500, 150, 279);
    TEST_ASSERT_TRUE(f >= 150 && f <= 279);
}

static void test_wrap_frequency_degenerate_band(void)
{
    TEST_ASSERT_EQUAL_UINT16(100, WrapFrequency(5000, 100, 100));
}

static void test_antenna_capacitance(void)
{
    TEST_ASSERT_EQUAL_UINT32(7000, AntennaCapacitance(0));
    TEST_ASSERT_EQUAL_UINT32(7095, AntennaCapacitance(1));
    TEST_ASSERT_EQUAL_UINT32(590585, AntennaCapacitance(6143));
}

static void test_resonant_inductance(void)
{
    // 1000 kHz with 84 pF: 301.6 uH
    TEST_ASSERT_UINT32_WITHIN(1, 302, ResonantInductance(1000, 84000));
    // 531 kHz with 300 pF: 299.5 uH
    TEST_ASSERT_UINT32_WITHIN(1, 300, ResonantInductance(531, 300000));
}

static void test_resonant_inductance_without_values(void)
{
    TEST_ASSERT_EQUAL_UINT32(0, ResonantInductance(0, 84000));
    TEST_ASSERT_EQUAL_UINT32(0, ResonantInductance(1000, 0));
}

static void test_snap_to_raster(void)
{
    TEST_ASSERT_EQUAL_UINT16(783, SnapToRaster(783, 9, 300, 3500));   // already on the raster
    TEST_ASSERT_EQUAL_UINT16(783, SnapToRaster(785, 9, 300, 3500));
    TEST_ASSERT_EQUAL_UINT16(792, SnapToRaster(788, 9, 300, 3500));
    TEST_ASSERT_EQUAL_UINT16(6000, SnapToRaster(6002, 5, 5500, 6500));
    TEST_ASSERT_EQUAL_UINT16(1234, SnapToRaster(1234, 1, 300, 3500)); // no raster
}

static void test_snap_to_raster_stays_inside_band(void)
{
    TEST_ASSERT_EQUAL_UINT16(306, SnapToRaster(301, 9, 300, 3500));   // 297 would be below the band
    TEST_ASSERT_EQUAL_UINT16(270, SnapToRaster(279, 9, 150, 275));    // 279 would be above the band
    TEST_ASSERT_EQUAL_UINT16(152, SnapToRaster(152, 9, 151, 152));    // band without a channel
}

static void test_step_on_raster_from_a_channel(void)
{
    TEST_ASSERT_EQUAL_INT32(10400, StepOnRaster(10390, 10, 1));
    TEST_ASSERT_EQUAL_INT32(10380, StepOnRaster(10390, 10, -1));
    TEST_ASSERT_EQUAL_INT32(10420, StepOnRaster(10390, 10, 3));
    TEST_ASSERT_EQUAL_INT32(774, StepOnRaster(783, 9, -1));
}

static void test_step_on_raster_from_between_channels(void)
{
    // The first step lands on the neighbouring channel
    TEST_ASSERT_EQUAL_INT32(10400, StepOnRaster(10393, 10, 1));
    TEST_ASSERT_EQUAL_INT32(10390, StepOnRaster(10393, 10, -1));
    TEST_ASSERT_EQUAL_INT32(10410, StepOnRaster(10393, 10, 2));
    TEST_ASSERT_EQUAL_INT32(10380, StepOnRaster(10393, 10, -2));
    TEST_ASSERT_EQUAL_INT32(792, StepOnRaster(785, 9, 1));
    TEST_ASSERT_EQUAL_INT32(783, StepOnRaster(785, 9, -1));
}

static void test_step_on_raster_without_raster(void)
{
    TEST_ASSERT_EQUAL_INT32(10394, StepOnRaster(10393, 1, 1));
    TEST_ASSERT_EQUAL_INT32(10391, StepOnRaster(10393, 1, -2));
    TEST_ASSERT_EQUAL_INT32(-2, StepOnRaster(1, 1, -3));     // the caller wraps into the band
    TEST_ASSERT_EQUAL_INT32(10393, StepOnRaster(10393, 10, 0));
}

void run_tuning_tests(void)
{
    RUN_TEST(test_wrap_frequency_inside_band);
    RUN_TEST(test_wrap_frequency_above_band_continues_at_bottom);
    RUN_TEST(test_wrap_frequency_below_band_continues_at_top);
    RUN_TEST(test_wrap_frequency_zero_preset_lands_in_band);
    RUN_TEST(test_wrap_frequency_negative_step_below_zero);
    RUN_TEST(test_wrap_frequency_degenerate_band);
    RUN_TEST(test_antenna_capacitance);
    RUN_TEST(test_resonant_inductance);
    RUN_TEST(test_resonant_inductance_without_values);
    RUN_TEST(test_snap_to_raster);
    RUN_TEST(test_snap_to_raster_stays_inside_band);
    RUN_TEST(test_step_on_raster_from_a_channel);
    RUN_TEST(test_step_on_raster_from_between_channels);
    RUN_TEST(test_step_on_raster_without_raster);
}
