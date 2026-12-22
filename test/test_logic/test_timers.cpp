#include "tests.h"

static void test_interval_timer(void)
{
    IntervalTimer timer(100);
    timer.Restart(1000);

    TEST_ASSERT_FALSE(timer.Due(1100));
    TEST_ASSERT_TRUE(timer.Due(1101));
    TEST_ASSERT_FALSE(timer.Due(1102));
    TEST_ASSERT_TRUE(timer.Due(1350));
    TEST_ASSERT_FALSE(timer.Due(1450));
}

static void test_interval_timer_survives_the_millis_overflow(void)
{
    IntervalTimer timer(100);
    timer.Restart(0xFFFFFFF0u);

    TEST_ASSERT_FALSE(timer.Due(0x00000010u));
    TEST_ASSERT_TRUE(timer.Due(0x00000055u));
}

static void test_one_shot_timer_fires_once(void)
{
    OneShotTimer timer;
    TEST_ASSERT_FALSE(timer.Pending());
    TEST_ASSERT_FALSE(timer.Take(5000));

    timer.Schedule(1000, 500);
    TEST_ASSERT_TRUE(timer.Pending());
    TEST_ASSERT_FALSE(timer.Take(1499));
    TEST_ASSERT_TRUE(timer.Take(1500));
    TEST_ASSERT_FALSE(timer.Pending());
    TEST_ASSERT_FALSE(timer.Take(1501));

    timer.Schedule(2000, 0);
    timer.Cancel();
    TEST_ASSERT_FALSE(timer.Take(2000));
}

static void test_one_shot_timer_stays_off_for_weeks(void)
{
    // The volume display compared millis() with a fixed point in time. After
    // 24.8 days that point seemed to lie in the future again.
    OneShotTimer timer;
    TEST_ASSERT_FALSE(timer.Pending());
    TEST_ASSERT_FALSE(timer.Take(0x80000001u));

    timer.Schedule(1000, 2000);
    TEST_ASSERT_TRUE(timer.Take(3000));
    TEST_ASSERT_FALSE(timer.Pending());
    TEST_ASSERT_FALSE(timer.Take(0x90000000u));
}

static void test_one_shot_timer_survives_the_millis_overflow(void)
{
    OneShotTimer timer;
    timer.Schedule(0xFFFFFFF0u, 100);

    TEST_ASSERT_FALSE(timer.Take(0xFFFFFFFFu));
    TEST_ASSERT_FALSE(timer.Take(0x00000053u));
    TEST_ASSERT_TRUE(timer.Take(0x00000054u));
}

void run_timers_tests(void)
{
    RUN_TEST(test_interval_timer);
    RUN_TEST(test_interval_timer_survives_the_millis_overflow);
    RUN_TEST(test_one_shot_timer_fires_once);
    RUN_TEST(test_one_shot_timer_stays_off_for_weeks);
    RUN_TEST(test_one_shot_timer_survives_the_millis_overflow);
}
