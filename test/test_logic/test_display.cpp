#include "tests.h"

static void test_marquee_interval_short_text(void)
{
    TEST_ASSERT_EQUAL_UINT32(200, MarqueeInterval(300, 10));
}

static void test_marquee_interval_long_text_does_not_underflow(void)
{
    // 31 characters used to make the unsigned subtraction wrap around,
    // which stopped the marquee completely.
    TEST_ASSERT_EQUAL_UINT32(50, MarqueeInterval(300, 31));
    TEST_ASSERT_EQUAL_UINT32(50, MarqueeInterval(300, 200));
}

static void test_marquee_interval_boundary(void)
{
    TEST_ASSERT_EQUAL_UINT32(60, MarqueeInterval(300, 24));
    TEST_ASSERT_EQUAL_UINT32(50, MarqueeInterval(300, 25));
}

static void test_display_ascii_plain_text(void)
{
    char out[32];
    TEST_ASSERT_EQUAL_UINT32(7, ToDisplayAscii("HR-Info", out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("HR-Info", out);
}

static void test_display_ascii_umlauts(void)
{
    char out[64];
    ToDisplayAscii("M\xC3\xBCnchen \xC3\x84rger Gru\xC3\x9F \xC3\x96l", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("Muenchen Aerger Gruss Oel", out);
}

static void test_display_ascii_accents_and_unknown(void)
{
    char out[64];
    // "Café" + euro sign (3 bytes) + emoji (4 bytes)
    ToDisplayAscii("Caf\xC3\xA9 \xE2\x82\xAC \xF0\x9F\x8E\xB5!", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("Cafe ? ?!", out);
}

static void test_display_ascii_truncates_safely(void)
{
    char out[5];
    size_t len = ToDisplayAscii("\xC3\xBC\xC3\xBC\xC3\xBC", out, sizeof(out));
    TEST_ASSERT_EQUAL_UINT32(4, len);
    TEST_ASSERT_EQUAL_STRING("ueue", out);
}

static void test_display_ascii_broken_utf8(void)
{
    char out[16];
    ToDisplayAscii("a\xC3", out, sizeof(out));   // sequence cut off at the end
    TEST_ASSERT_EQUAL_STRING("a", out);

    ToDisplayAscii("a\x80" "b", out, sizeof(out)); // stray continuation byte
    TEST_ASSERT_EQUAL_STRING("ab", out);

    ToDisplayAscii(NULL, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("", out);
}

void run_display_tests(void)
{
    RUN_TEST(test_marquee_interval_short_text);
    RUN_TEST(test_marquee_interval_long_text_does_not_underflow);
    RUN_TEST(test_marquee_interval_boundary);
    RUN_TEST(test_display_ascii_plain_text);
    RUN_TEST(test_display_ascii_umlauts);
    RUN_TEST(test_display_ascii_accents_and_unknown);
    RUN_TEST(test_display_ascii_truncates_safely);
    RUN_TEST(test_display_ascii_broken_utf8);
}
