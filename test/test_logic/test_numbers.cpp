#include "tests.h"

static void test_wrap_index_previous_from_first_goes_to_last(void)
{
    // This is the case that used to crash: "previous category" from entry 0.
    TEST_ASSERT_EQUAL_INT(8, WrapIndex(0 - 1, 9));
    TEST_ASSERT_EQUAL_INT(9, WrapIndex(0 - 1, 10));
}

static void test_wrap_index_next_from_last_goes_to_first(void)
{
    TEST_ASSERT_EQUAL_INT(0, WrapIndex(8 + 1, 9));
}

static void test_wrap_index_inside_range_is_unchanged(void)
{
    TEST_ASSERT_EQUAL_INT(4, WrapIndex(4, 9));
}

static void test_wrap_index_empty_list(void)
{
    TEST_ASSERT_EQUAL_INT(0, WrapIndex(3, 0));
    TEST_ASSERT_EQUAL_INT(0, WrapIndex(-1, 0));
}

void run_numbers_tests(void)
{
    RUN_TEST(test_wrap_index_previous_from_first_goes_to_last);
    RUN_TEST(test_wrap_index_next_from_last_goes_to_first);
    RUN_TEST(test_wrap_index_inside_range_is_unchanged);
    RUN_TEST(test_wrap_index_empty_list);
}
