#include "tests.h"

static void test_scale_to_duty(void)
{
    TEST_ASSERT_EQUAL_UINT32(0, ScaleToDuty(8800, 8800, 10800, 255));
    TEST_ASSERT_EQUAL_UINT32(255, ScaleToDuty(10800, 8800, 10800, 255));
    TEST_ASSERT_EQUAL_UINT32(127, ScaleToDuty(9800, 8800, 10800, 255));
    TEST_ASSERT_EQUAL_UINT32(0, ScaleToDuty(100, 8800, 10800, 255));
    TEST_ASSERT_EQUAL_UINT32(255, ScaleToDuty(20000, 8800, 10800, 255));
    TEST_ASSERT_EQUAL_UINT32(0, ScaleToDuty(5, 10, 10, 255));
}

static void test_scale_to_range(void)
{
    TEST_ASSERT_EQUAL_INT32(0, ScaleToRange(8800, 8800, 10800, 0, 4095));
    TEST_ASSERT_EQUAL_INT32(4095, ScaleToRange(10800, 8800, 10800, 0, 4095));
    TEST_ASSERT_EQUAL_INT32(2047, ScaleToRange(9800, 8800, 10800, 0, 4095));

    // Clamped at both ends
    TEST_ASSERT_EQUAL_INT32(0, ScaleToRange(100, 8800, 10800, 0, 4095));
    TEST_ASSERT_EQUAL_INT32(4095, ScaleToRange(20000, 8800, 10800, 0, 4095));

    // A trimmed meter: the scale starts and ends inside the DAC range
    TEST_ASSERT_EQUAL_INT32(200, ScaleToRange(0, 0, 80, 200, 3800));
    TEST_ASSERT_EQUAL_INT32(2000, ScaleToRange(40, 0, 80, 200, 3800));
    TEST_ASSERT_EQUAL_INT32(3800, ScaleToRange(80, 0, 80, 200, 3800));

    // Centre zero meter with a signed value
    TEST_ASSERT_EQUAL_INT32(2047, ScaleToRange(0, -60, 60, 0, 4095));
    TEST_ASSERT_EQUAL_INT32(0, ScaleToRange(-100, -60, 60, 0, 4095));

    // Backwards
    TEST_ASSERT_EQUAL_INT32(4095, ScaleToRange(-60, -60, 60, 4095, 0));
    TEST_ASSERT_EQUAL_INT32(0, ScaleToRange(60, -60, 60, 4095, 0));
    TEST_ASSERT_EQUAL_INT32(3072, ScaleToRange(-30, -60, 60, 4095, 0));

    // Empty range
    TEST_ASSERT_EQUAL_INT32(7, ScaleToRange(5, 10, 10, 7, 4095));
}

static void test_scale_along_points(void)
{
    // A scale that is not evenly divided: its middle comes early
    const ScalePoint points[] = {{8800, 0}, {9800, 1400}, {10800, 4000}};

    // On the points
    TEST_ASSERT_EQUAL_INT32(0, ScaleAlongPoints(8800, points, 3));
    TEST_ASSERT_EQUAL_INT32(1400, ScaleAlongPoints(9800, points, 3));
    TEST_ASSERT_EQUAL_INT32(4000, ScaleAlongPoints(10800, points, 3));

    // Straight in between
    TEST_ASSERT_EQUAL_INT32(700, ScaleAlongPoints(9300, points, 3));
    TEST_ASSERT_EQUAL_INT32(2700, ScaleAlongPoints(10300, points, 3));

    // Clamped at both ends
    TEST_ASSERT_EQUAL_INT32(0, ScaleAlongPoints(6400, points, 3));
    TEST_ASSERT_EQUAL_INT32(4000, ScaleAlongPoints(20000, points, 3));

    // A single point, and none at all
    TEST_ASSERT_EQUAL_INT32(0, ScaleAlongPoints(9300, points, 1));
    TEST_ASSERT_EQUAL_INT32(0, ScaleAlongPoints(9300, nullptr, 0));
}

static void test_mcp4728_multi_write(void)
{
    uint8_t bytes[3];

    Mcp4728MultiWrite(0, 0, bytes);
    TEST_ASSERT_EQUAL_HEX8(0x40, bytes[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00, bytes[1]);
    TEST_ASSERT_EQUAL_HEX8(0x00, bytes[2]);

    Mcp4728MultiWrite(1, 0x0ABC, bytes);
    TEST_ASSERT_EQUAL_HEX8(0x42, bytes[0]);
    TEST_ASSERT_EQUAL_HEX8(0x0A, bytes[1]);
    TEST_ASSERT_EQUAL_HEX8(0xBC, bytes[2]);

    Mcp4728MultiWrite(2, 4095, bytes);
    TEST_ASSERT_EQUAL_HEX8(0x44, bytes[0]);
    TEST_ASSERT_EQUAL_HEX8(0x0F, bytes[1]);
    TEST_ASSERT_EQUAL_HEX8(0xFF, bytes[2]);

    // Too large a value must not reach the reference, power down or gain bits
    Mcp4728MultiWrite(3, 0xFFFF, bytes);
    TEST_ASSERT_EQUAL_HEX8(0x46, bytes[0]);
    TEST_ASSERT_EQUAL_HEX8(0x0F, bytes[1]);
    TEST_ASSERT_EQUAL_HEX8(0xFF, bytes[2]);
}

void run_meters_tests(void)
{
    RUN_TEST(test_scale_to_duty);
    RUN_TEST(test_scale_to_range);
    RUN_TEST(test_scale_along_points);
    RUN_TEST(test_mcp4728_multi_write);
}
