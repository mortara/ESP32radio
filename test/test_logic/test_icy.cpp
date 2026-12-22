#include "tests.h"

static void test_parse_stream_title(void)
{
    char title[64];

    TEST_ASSERT_TRUE(ParseStreamTitle("StreamTitle='Artist - Song';StreamUrl='';", title, sizeof(title)));
    TEST_ASSERT_EQUAL_STRING("Artist - Song", title);
}

static void test_parse_stream_title_with_apostrophe(void)
{
    char title[64];

    TEST_ASSERT_TRUE(ParseStreamTitle("StreamTitle='Don't Stop';", title, sizeof(title)));
    TEST_ASSERT_EQUAL_STRING("Don't Stop", title);
}

static void test_parse_stream_title_missing(void)
{
    char title[64];

    TEST_ASSERT_FALSE(ParseStreamTitle("StreamUrl='http://x';", title, sizeof(title)));
    TEST_ASSERT_EQUAL_STRING("", title);
}

static void test_parse_stream_title_truncates(void)
{
    char title[8];

    TEST_ASSERT_TRUE(ParseStreamTitle("StreamTitle='0123456789';", title, sizeof(title)));
    TEST_ASSERT_EQUAL_STRING("0123456", title);
}

static void test_icy_passthrough_without_metadata(void)
{
    IcyParser parser;
    parser.Reset(0);

    uint8_t in[] = {1, 2, 3, 4, 5};
    uint8_t out[5];

    TEST_ASSERT_EQUAL_UINT32(5, parser.Feed(in, 5, out));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(in, out, 5);
    TEST_ASSERT_FALSE(parser.TakeTitleChanged());
}

// Builds a stream: 4 audio bytes, metadata block, 4 audio bytes, empty block, 2 audio bytes

static size_t buildIcyStream(uint8_t *stream)
{
    const char *meta = "StreamTitle='Hello';";
    size_t metaLen = strlen(meta);     // 20 -> 2 blocks of 16 bytes
    size_t pos = 0;

    for (uint8_t i = 0; i < 4; i++)
        stream[pos++] = (uint8_t)(0xA0 + i);

    stream[pos++] = 2;
    memset(&stream[pos], 0, 32);
    memcpy(&stream[pos], meta, metaLen);
    pos += 32;

    for (uint8_t i = 0; i < 4; i++)
        stream[pos++] = (uint8_t)(0xB0 + i);

    stream[pos++] = 0;

    stream[pos++] = 0xC0;
    stream[pos++] = 0xC1;

    return pos;
}

static void test_icy_strips_metadata_and_reports_title(void)
{
    uint8_t stream[64];
    size_t len = buildIcyStream(stream);

    IcyParser parser;
    parser.Reset(4);

    uint8_t out[64];
    size_t audio = parser.Feed(stream, len, out);

    uint8_t expected[] = {0xA0, 0xA1, 0xA2, 0xA3, 0xB0, 0xB1, 0xB2, 0xB3, 0xC0, 0xC1};
    TEST_ASSERT_EQUAL_UINT32(sizeof(expected), audio);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, out, sizeof(expected));

    TEST_ASSERT_TRUE(parser.TakeTitleChanged());
    TEST_ASSERT_FALSE(parser.TakeTitleChanged());
    TEST_ASSERT_EQUAL_STRING("Hello", parser.Title());
}

static void test_icy_works_byte_by_byte_and_in_place(void)
{
    uint8_t stream[64];
    size_t len = buildIcyStream(stream);

    IcyParser parser;
    parser.Reset(4);

    uint8_t collected[64];
    size_t audio = 0;

    // Chunk boundaries anywhere must not matter; feed in place (in == out)
    for (size_t i = 0; i < len; i++)
    {
        uint8_t b = stream[i];
        size_t n = parser.Feed(&b, 1, &b);
        if (n == 1)
            collected[audio++] = b;
    }

    uint8_t expected[] = {0xA0, 0xA1, 0xA2, 0xA3, 0xB0, 0xB1, 0xB2, 0xB3, 0xC0, 0xC1};
    TEST_ASSERT_EQUAL_UINT32(sizeof(expected), audio);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, collected, sizeof(expected));
    TEST_ASSERT_EQUAL_STRING("Hello", parser.Title());
}

static void test_icy_oversized_metadata_block_does_not_overflow(void)
{
    // 255 * 16 = 4080 bytes of metadata, far more than the parser buffers
    static uint8_t stream[2 + 4080 + 2];
    size_t pos = 0;

    stream[pos++] = 0x11;
    stream[pos++] = 255;
    memset(&stream[pos], 'x', 4080);
    memcpy(&stream[pos], "StreamTitle='Big';", 18);
    pos += 4080;
    stream[pos++] = 0x22;

    IcyParser parser;
    parser.Reset(1);

    static uint8_t out[sizeof(stream)];
    size_t audio = parser.Feed(stream, pos, out);

    TEST_ASSERT_EQUAL_UINT32(2, audio);
    TEST_ASSERT_EQUAL_UINT8(0x11, out[0]);
    TEST_ASSERT_EQUAL_UINT8(0x22, out[1]);
    TEST_ASSERT_EQUAL_STRING("Big", parser.Title());
}

static void test_icy_reset_clears_title(void)
{
    uint8_t stream[64];
    size_t len = buildIcyStream(stream);
    uint8_t out[64];

    IcyParser parser;
    parser.Reset(4);
    parser.Feed(stream, len, out);

    parser.Reset(0);
    TEST_ASSERT_EQUAL_STRING("", parser.Title());
    TEST_ASSERT_FALSE(parser.TakeTitleChanged());
}

void run_icy_tests(void)
{
    RUN_TEST(test_parse_stream_title);
    RUN_TEST(test_parse_stream_title_with_apostrophe);
    RUN_TEST(test_parse_stream_title_missing);
    RUN_TEST(test_parse_stream_title_truncates);
    RUN_TEST(test_icy_passthrough_without_metadata);
    RUN_TEST(test_icy_strips_metadata_and_reports_title);
    RUN_TEST(test_icy_works_byte_by_byte_and_in_place);
    RUN_TEST(test_icy_oversized_metadata_block_does_not_overflow);
    RUN_TEST(test_icy_reset_clears_title);
}
