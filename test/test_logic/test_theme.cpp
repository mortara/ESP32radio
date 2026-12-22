#include "tests.h"

static void test_theme_names(void)
{
    TEST_ASSERT_EQUAL_INT(0, ThemeIndex("classic"));
    TEST_ASSERT_EQUAL_INT(1, ThemeIndex("modern"));
    TEST_ASSERT_EQUAL_INT(2, ThemeIndex("rs555"));
    TEST_ASSERT_EQUAL_INT(-1, ThemeIndex("RS555"));
    TEST_ASSERT_EQUAL_INT(-1, ThemeIndex(""));
    TEST_ASSERT_EQUAL_INT(-1, ThemeIndex("modern; Path=/"));
    TEST_ASSERT_EQUAL_INT(-1, ThemeIndex(NULL));

    // Every stored number leads back to its name
    for(int i = 0; i < ThemeCount; i++)
        TEST_ASSERT_EQUAL_INT(i, ThemeIndex(ThemeName(i)));

    TEST_ASSERT_NULL(ThemeName(-1));
    TEST_ASSERT_NULL(ThemeName(ThemeCount));
}

void run_theme_tests(void)
{
    RUN_TEST(test_theme_names);
}
