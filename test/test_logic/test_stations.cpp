#include "tests.h"

static void test_station_name(void)
{
    TEST_ASSERT_TRUE(RadioLogic::ValidStationName("HR-Info"));
    TEST_ASSERT_TRUE(RadioLogic::ValidStationName("1234567890123456789012345678901234567890"));   // 40
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName("12345678901234567890123456789012345678901")); // 41
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName(""));
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName("   "));
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName("a\nb"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName(NULL));
}

static void test_station_name_counts_characters_not_bytes(void)
{
    // 40 x "ä" = 80 bytes
    char name[81];
    for (int i = 0; i < 40; i++)
    {
        name[2 * i] = (char)0xC3;
        name[2 * i + 1] = (char)0xA4;
    }
    name[80] = '\0';
    TEST_ASSERT_TRUE(RadioLogic::ValidStationName(name));
}

static void test_stream_url(void)
{
    TEST_ASSERT_TRUE(RadioLogic::ValidStreamUrl("http://st01.sslstream.dlf.de/dlf/01/128/mp3/stream.mp3"));
    TEST_ASSERT_TRUE(RadioLogic::ValidStreamUrl("https://a"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl("http://"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl("https://"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl("ftp://example.org/a.mp3"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl("example.org/a.mp3"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl("http://exa mple.org/"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl("http://example.org/\r\nX: y"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl(""));
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl(NULL));
}

static void test_stream_url_length_limit(void)
{
    char url[260];
    memset(url, 'a', sizeof(url));
    memcpy(url, "http://", 7);
    url[250] = '\0';
    TEST_ASSERT_TRUE(RadioLogic::ValidStreamUrl(url));  // 250
    url[250] = 'a';
    url[251] = '\0';
    TEST_ASSERT_FALSE(RadioLogic::ValidStreamUrl(url)); // 251
}

static void test_preset_frequency(void)
{
    TEST_ASSERT_TRUE(RadioLogic::ValidPresetFrequency(0, 8790, 10800));
    TEST_ASSERT_TRUE(RadioLogic::ValidPresetFrequency(8790, 8790, 10800));
    TEST_ASSERT_TRUE(RadioLogic::ValidPresetFrequency(10800, 8790, 10800));
    TEST_ASSERT_FALSE(RadioLogic::ValidPresetFrequency(8789, 8790, 10800));
    TEST_ASSERT_FALSE(RadioLogic::ValidPresetFrequency(10801, 8790, 10800));
    TEST_ASSERT_FALSE(RadioLogic::ValidPresetFrequency(70000, 150, 279));
}

void run_stations_tests(void)
{
    RUN_TEST(test_station_name);
    RUN_TEST(test_station_name_counts_characters_not_bytes);
    RUN_TEST(test_stream_url);
    RUN_TEST(test_stream_url_length_limit);
    RUN_TEST(test_preset_frequency);
}
