#include "tests.h"

static void test_relay_outputs_channels(void)
{
    TEST_ASSERT_EQUAL_HEX8(0x03, RelayOutputs(1, false));
    TEST_ASSERT_EQUAL_HEX8(0x0C, RelayOutputs(2, false));
    TEST_ASSERT_EQUAL_HEX8(0x30, RelayOutputs(3, false));
}

static void test_relay_outputs_antenna_is_independent_of_channel(void)
{
    TEST_ASSERT_EQUAL_HEX8(0x40, RelayOutputs(0, true));
    TEST_ASSERT_EQUAL_HEX8(0x4C, RelayOutputs(2, true));
}

static void test_relay_outputs_unknown_channel_switches_nothing(void)
{
    TEST_ASSERT_EQUAL_HEX8(0x00, RelayOutputs(0, false));
    TEST_ASSERT_EQUAL_HEX8(0x00, RelayOutputs(4, false));   // the former fourth channel is the antenna now
    TEST_ASSERT_EQUAL_HEX8(0x00, RelayOutputs(255, false));
}

void run_relays_tests(void)
{
    RUN_TEST(test_relay_outputs_channels);
    RUN_TEST(test_relay_outputs_antenna_is_independent_of_channel);
    RUN_TEST(test_relay_outputs_unknown_channel_switches_nothing);
}
