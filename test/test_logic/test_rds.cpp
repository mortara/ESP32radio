#include "tests.h"

static void test_rds_clock_time(void)
{
    // 2026-12-18 21:14 UTC, Modified Julian Date 61392
    int64_t utc = 0;
    TEST_ASSERT_TRUE(RdsClockTimeToUtc(0x4001, 0xDFA1, 0x5380, utc));
    TEST_ASSERT_TRUE(utc == 1797628440LL);
}

static void test_rds_clock_time_rejects_other_groups_and_nonsense(void)
{
    int64_t utc = 0;
    TEST_ASSERT_FALSE(RdsClockTimeToUtc(0x2001, 0xDFA1, 0x5380, utc)); // group 2A (radio text)
    TEST_ASSERT_FALSE(RdsClockTimeToUtc(0x4801, 0xDFA1, 0x5380, utc)); // group 4B
    TEST_ASSERT_FALSE(RdsClockTimeToUtc(0x4001, 0xDFA1, 0x8380, utc)); // hour 24
    TEST_ASSERT_FALSE(RdsClockTimeToUtc(0x4001, 0xDFA1, 0x5F00, utc)); // minute 60
    TEST_ASSERT_FALSE(RdsClockTimeToUtc(0x4000, 0x0002, 0x0000, utc)); // date before 1970
}

static void test_rds_name_to_utf8(void)
{
    char out[17];

    TEST_ASSERT_EQUAL(5, RdsNameToUtf8("NDR 2   ", 8, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("NDR 2", out);

    // Shorter than 8 characters, with leading blanks
    TEST_ASSERT_EQUAL(3, RdsNameToUtf8("  HR3", 5, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("HR3", out);

    // Umlauts of the RDS character set
    TEST_ASSERT_EQUAL(9, RdsNameToUtf8("S\x91\x97\x99\x8D", 5, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("S\xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F", out);

    // Eight umlauts fit, they need 16 bytes
    TEST_ASSERT_EQUAL(16, RdsNameToUtf8("\xD1\xD7\xD9\xD1\xD7\xD9\xD1\xD7", 8, out, sizeof(out)));

    // Control characters and unknown codes become blanks, never part of the text
    TEST_ASSERT_EQUAL(4, RdsNameToUtf8("A\x01\xF0" "B", 4, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("A  B", out);

    // Never reads past 8 characters or a terminating 0
    TEST_ASSERT_EQUAL(8, RdsNameToUtf8("ABCDEFGHIJ", 10, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("ABCDEFGH", out);
    TEST_ASSERT_EQUAL(0, RdsNameToUtf8(NULL, 8, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("", out);

    // A small buffer truncates between characters
    char tiny[4];
    TEST_ASSERT_EQUAL(3, RdsNameToUtf8("A\x91" "BC", 4, tiny, sizeof(tiny)));
    TEST_ASSERT_EQUAL_STRING("A\xC3\xA4", tiny);
}

static void test_plausible_time(void)
{
    TEST_ASSERT_FALSE(PlausibleTime(0));
    TEST_ASSERT_FALSE(PlausibleTime(EarliestPlausibleTime));
    TEST_ASSERT_TRUE(PlausibleTime(EarliestPlausibleTime + 1));
}

void run_rds_tests(void)
{
    RUN_TEST(test_rds_clock_time);
    RUN_TEST(test_rds_clock_time_rejects_other_groups_and_nonsense);
    RUN_TEST(test_rds_name_to_utf8);
    RUN_TEST(test_plausible_time);
}
