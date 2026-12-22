#include "tests.h"

static void test_button_fires_once_while_held(void)
{
    ButtonBank bank(40);

    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x01, 0));   // seen, not yet stable
    TEST_ASSERT_EQUAL_UINT8(0x01, bank.Update(0x01, 50)); // stable -> fires

    // Holding the button must not fire again (this used to repeat every 200 ms)
    for (uint32_t t = 100; t < 5000; t += 50)
        TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x01, t));

    TEST_ASSERT_EQUAL_UINT8(0x01, bank.Held());
}

static void test_button_fires_again_after_release(void)
{
    ButtonBank bank(40);

    bank.Update(0x04, 0);
    TEST_ASSERT_EQUAL_UINT8(0x04, bank.Update(0x04, 50));
    bank.Update(0x00, 100);
    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x00, 150));
    TEST_ASSERT_EQUAL_UINT8(0, bank.Held());
    bank.Update(0x04, 200);
    TEST_ASSERT_EQUAL_UINT8(0x04, bank.Update(0x04, 250));
}

static void test_button_bounce_is_ignored(void)
{
    ButtonBank bank(40);

    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x01, 0));
    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x00, 10));
    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x01, 20));
    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x00, 30));
    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x00, 100));
    TEST_ASSERT_EQUAL_UINT8(0, bank.Held());
}

static void test_button_repeat_only_for_masked_buttons(void)
{
    // bit 1 repeats, bit 0 does not
    ButtonBank bank(40, 0x02, 600, 200);

    bank.Update(0x03, 0);
    TEST_ASSERT_EQUAL_UINT8(0x03, bank.Update(0x03, 50));

    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x03, 600));     // before repeat delay
    TEST_ASSERT_EQUAL_UINT8(0x02, bank.Update(0x03, 650));  // first repeat
    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x03, 800));
    TEST_ASSERT_EQUAL_UINT8(0x02, bank.Update(0x03, 850));  // next repeat
}

static void test_button_long_press_reported_once(void)
{
    ButtonBank bank(40, 0, 600, 200, 1500);

    bank.Update(0x10, 0);
    bank.Update(0x10, 50);
    TEST_ASSERT_EQUAL_UINT8(0, bank.TakeLongPressed());

    bank.Update(0x10, 1000);
    TEST_ASSERT_EQUAL_UINT8(0, bank.TakeLongPressed());

    bank.Update(0x10, 1600);
    TEST_ASSERT_EQUAL_UINT8(0x10, bank.TakeLongPressed());

    bank.Update(0x10, 3000);
    TEST_ASSERT_EQUAL_UINT8(0, bank.TakeLongPressed());
}

static void test_button_works_across_millis_overflow(void)
{
    ButtonBank bank(40);

    uint32_t t = 0xFFFFFFF0u;
    bank.Update(0x01, t);
    TEST_ASSERT_EQUAL_UINT8(0x01, bank.Update(0x01, t + 50)); // wrapped around
}

static void test_lowest_bit(void)
{
    TEST_ASSERT_EQUAL_INT(-1, LowestBit(0));
    TEST_ASSERT_EQUAL_INT(0, LowestBit(0x01));
    TEST_ASSERT_EQUAL_INT(3, LowestBit(0x18));
    TEST_ASSERT_EQUAL_INT(7, LowestBit(0x80));
}

static void test_dial_steps(void)
{
    TEST_ASSERT_EQUAL_INT32(0, DialSteps(0));
    TEST_ASSERT_EQUAL_INT32(1, DialSteps(1));
    TEST_ASSERT_EQUAL_INT32(-1, DialSteps(-4));
    TEST_ASSERT_EQUAL_INT32(1, DialSteps(9));
    TEST_ASSERT_EQUAL_INT32(2, DialSteps(10));
    TEST_ASSERT_EQUAL_INT32(-3, DialSteps(-15));
}

void run_buttons_tests(void)
{
    RUN_TEST(test_button_fires_once_while_held);
    RUN_TEST(test_button_fires_again_after_release);
    RUN_TEST(test_button_bounce_is_ignored);
    RUN_TEST(test_button_repeat_only_for_masked_buttons);
    RUN_TEST(test_button_long_press_reported_once);
    RUN_TEST(test_button_works_across_millis_overflow);
    RUN_TEST(test_lowest_bit);
    RUN_TEST(test_dial_steps);
}
