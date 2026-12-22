#include "tests.h"

static void test_debug_switch_is_on_while_button_7_is_latched(void)
{
    // Port byte of the clock button expander: 0 = pressed, button 7 is bit 6
    TEST_ASSERT_TRUE(DebugSwitchOn(true, 0xBF));
    TEST_ASSERT_FALSE(DebugSwitchOn(true, 0xFF));

    // The other buttons do not matter
    TEST_ASSERT_TRUE(DebugSwitchOn(true, 0xA0));
    TEST_ASSERT_FALSE(DebugSwitchOn(true, 0x40));
}

static void test_debug_switch_is_off_if_the_expander_does_not_answer(void)
{
    // Whatever stands in the byte then: a failed read is never "pressed"
    TEST_ASSERT_FALSE(DebugSwitchOn(false, 0x00));
    TEST_ASSERT_FALSE(DebugSwitchOn(false, 0xBF));
}

static void test_rescue_button_wins_over_the_debug_switch(void)
{
    // Button 8 (bit 7) is the rescue mode, the smaller of the two
    TEST_ASSERT_FALSE(DebugSwitchOn(true, 0x3F));
}

static void test_mode_switch_restarts_after_it_stayed_in_the_other_position(void)
{
    ModeSwitch sw(false, 1000);

    TEST_ASSERT_FALSE(sw.Update(true, false, 100));
    TEST_ASSERT_FALSE(sw.Update(true, true, 200));
    TEST_ASSERT_FALSE(sw.Update(true, true, 1199));
    TEST_ASSERT_TRUE(sw.Update(true, true, 1200));
}

static void test_mode_switch_works_in_both_directions(void)
{
    // Started in debug mode, switch released
    ModeSwitch sw(true, 1000);

    TEST_ASSERT_FALSE(sw.Update(true, true, 0));
    TEST_ASSERT_FALSE(sw.Update(true, false, 500));
    TEST_ASSERT_TRUE(sw.Update(true, false, 1500));
}

static void test_mode_switch_starts_again_after_a_bounce(void)
{
    ModeSwitch sw(false, 1000);

    TEST_ASSERT_FALSE(sw.Update(true, true, 0));
    TEST_ASSERT_FALSE(sw.Update(true, false, 900));
    TEST_ASSERT_FALSE(sw.Update(true, true, 950));
    TEST_ASSERT_FALSE(sw.Update(true, true, 1900));
    TEST_ASSERT_TRUE(sw.Update(true, true, 1950));
}

static void test_mode_switch_does_not_count_failed_reads(void)
{
    ModeSwitch sw(true, 1000);

    // A dead bus looks like "not pressed": that must not end debug mode
    TEST_ASSERT_FALSE(sw.Update(false, false, 0));
    TEST_ASSERT_FALSE(sw.Update(false, false, 5000));

    // And it breaks a run that had started
    TEST_ASSERT_FALSE(sw.Update(true, false, 6000));
    TEST_ASSERT_FALSE(sw.Update(false, false, 6500));
    TEST_ASSERT_FALSE(sw.Update(true, false, 7100));
    TEST_ASSERT_TRUE(sw.Update(true, false, 8100));
}

static void test_mode_switch_survives_the_millis_overflow(void)
{
    ModeSwitch sw(false, 1000);

    TEST_ASSERT_FALSE(sw.Update(true, true, 0xFFFFFE00u));
    TEST_ASSERT_FALSE(sw.Update(true, true, 0x00000100u));
    TEST_ASSERT_TRUE(sw.Update(true, true, 0x000001E8u));
}

void run_mode_switch_tests(void)
{
    RUN_TEST(test_debug_switch_is_on_while_button_7_is_latched);
    RUN_TEST(test_debug_switch_is_off_if_the_expander_does_not_answer);
    RUN_TEST(test_rescue_button_wins_over_the_debug_switch);
    RUN_TEST(test_mode_switch_restarts_after_it_stayed_in_the_other_position);
    RUN_TEST(test_mode_switch_works_in_both_directions);
    RUN_TEST(test_mode_switch_starts_again_after_a_bounce);
    RUN_TEST(test_mode_switch_does_not_count_failed_reads);
    RUN_TEST(test_mode_switch_survives_the_millis_overflow);
}
