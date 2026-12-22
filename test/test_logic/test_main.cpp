// Host tests for lib/RadioLogic.  Run with:  pio test -e native

#include <unity.h>
#include <radio_logic.h>

using namespace RadioLogic;

void setUp(void) {}
void tearDown(void) {}

// --- WrapIndex ---------------------------------------------------------------

void test_wrap_index_previous_from_first_goes_to_last(void)
{
    // This is the case that used to crash: "previous category" from entry 0.
    TEST_ASSERT_EQUAL_INT(8, WrapIndex(0 - 1, 9));
    TEST_ASSERT_EQUAL_INT(9, WrapIndex(0 - 1, 10));
}

void test_wrap_index_next_from_last_goes_to_first(void)
{
    TEST_ASSERT_EQUAL_INT(0, WrapIndex(8 + 1, 9));
}

void test_wrap_index_inside_range_is_unchanged(void)
{
    TEST_ASSERT_EQUAL_INT(4, WrapIndex(4, 9));
}

void test_wrap_index_empty_list(void)
{
    TEST_ASSERT_EQUAL_INT(0, WrapIndex(3, 0));
    TEST_ASSERT_EQUAL_INT(0, WrapIndex(-1, 0));
}

// --- WrapFrequency -----------------------------------------------------------

void test_wrap_frequency_inside_band(void)
{
    TEST_ASSERT_EQUAL_UINT16(10390, WrapFrequency(10390, 8790, 10800));
}

void test_wrap_frequency_above_band_continues_at_bottom(void)
{
    TEST_ASSERT_EQUAL_UINT16(8800, WrapFrequency(10810, 8790, 10800));
}

void test_wrap_frequency_below_band_continues_at_top(void)
{
    TEST_ASSERT_EQUAL_UINT16(10790, WrapFrequency(8780, 8790, 10800));
}

void test_wrap_frequency_zero_preset_lands_in_band(void)
{
    uint16_t f = WrapFrequency(0, 8790, 10800);
    TEST_ASSERT_TRUE(f >= 8790 && f <= 10800);

    f = WrapFrequency(0, 150, 279);
    TEST_ASSERT_TRUE(f >= 150 && f <= 279);
}

void test_wrap_frequency_negative_step_below_zero(void)
{
    // currentFrequency - step can become negative on long wave
    uint16_t f = WrapFrequency(150 - 500, 150, 279);
    TEST_ASSERT_TRUE(f >= 150 && f <= 279);
}

void test_wrap_frequency_degenerate_band(void)
{
    TEST_ASSERT_EQUAL_UINT16(100, WrapFrequency(5000, 100, 100));
}

// --- MarqueeInterval ---------------------------------------------------------

void test_marquee_interval_short_text(void)
{
    TEST_ASSERT_EQUAL_UINT32(200, MarqueeInterval(300, 10));
}

void test_marquee_interval_long_text_does_not_underflow(void)
{
    // 31 characters used to make the unsigned subtraction wrap around,
    // which stopped the marquee completely.
    TEST_ASSERT_EQUAL_UINT32(50, MarqueeInterval(300, 31));
    TEST_ASSERT_EQUAL_UINT32(50, MarqueeInterval(300, 200));
}

void test_marquee_interval_boundary(void)
{
    TEST_ASSERT_EQUAL_UINT32(60, MarqueeInterval(300, 24));
    TEST_ASSERT_EQUAL_UINT32(50, MarqueeInterval(300, 25));
}

// --- ScaleToDuty -------------------------------------------------------------

void test_scale_to_duty(void)
{
    TEST_ASSERT_EQUAL_UINT32(0, ScaleToDuty(8800, 8800, 10800, 255));
    TEST_ASSERT_EQUAL_UINT32(255, ScaleToDuty(10800, 8800, 10800, 255));
    TEST_ASSERT_EQUAL_UINT32(127, ScaleToDuty(9800, 8800, 10800, 255));
    TEST_ASSERT_EQUAL_UINT32(0, ScaleToDuty(100, 8800, 10800, 255));
    TEST_ASSERT_EQUAL_UINT32(255, ScaleToDuty(20000, 8800, 10800, 255));
    TEST_ASSERT_EQUAL_UINT32(0, ScaleToDuty(5, 10, 10, 255));
}

// --- Analog meters -------------------------------------------------------------

void test_scale_to_range(void)
{
    TEST_ASSERT_EQUAL_INT32(0, ScaleToRange(8800, 8800, 10800, 0, 4095));
    TEST_ASSERT_EQUAL_INT32(4095, ScaleToRange(10800, 8800, 10800, 0, 4095));
    TEST_ASSERT_EQUAL_INT32(2047, ScaleToRange(9800, 8800, 10800, 0, 4095));

    // Clamped at both ends
    TEST_ASSERT_EQUAL_INT32(0, ScaleToRange(100, 8800, 10800, 0, 4095));
    TEST_ASSERT_EQUAL_INT32(4095, ScaleToRange(20000, 8800, 10800, 0, 4095));

    // A trimmed meter: the scale starts and ends inside the DAC range
    TEST_ASSERT_EQUAL_INT32(200, ScaleToRange(0, 0, 80, 200, 3800));
    TEST_ASSERT_EQUAL_INT32(2000, ScaleToRange(40, 0, 80, 200, 3800));
    TEST_ASSERT_EQUAL_INT32(3800, ScaleToRange(80, 0, 80, 200, 3800));

    // Centre zero meter with a signed value
    TEST_ASSERT_EQUAL_INT32(2047, ScaleToRange(0, -60, 60, 0, 4095));
    TEST_ASSERT_EQUAL_INT32(0, ScaleToRange(-100, -60, 60, 0, 4095));

    // Backwards
    TEST_ASSERT_EQUAL_INT32(4095, ScaleToRange(-60, -60, 60, 4095, 0));
    TEST_ASSERT_EQUAL_INT32(0, ScaleToRange(60, -60, 60, 4095, 0));
    TEST_ASSERT_EQUAL_INT32(3072, ScaleToRange(-30, -60, 60, 4095, 0));

    // Empty range
    TEST_ASSERT_EQUAL_INT32(7, ScaleToRange(5, 10, 10, 7, 4095));
}

void test_scale_along_points(void)
{
    // A scale that is not evenly divided: its middle comes early
    const ScalePoint points[] = {{8800, 0}, {9800, 1400}, {10800, 4000}};

    // On the points
    TEST_ASSERT_EQUAL_INT32(0, ScaleAlongPoints(8800, points, 3));
    TEST_ASSERT_EQUAL_INT32(1400, ScaleAlongPoints(9800, points, 3));
    TEST_ASSERT_EQUAL_INT32(4000, ScaleAlongPoints(10800, points, 3));

    // Straight in between
    TEST_ASSERT_EQUAL_INT32(700, ScaleAlongPoints(9300, points, 3));
    TEST_ASSERT_EQUAL_INT32(2700, ScaleAlongPoints(10300, points, 3));

    // Clamped at both ends
    TEST_ASSERT_EQUAL_INT32(0, ScaleAlongPoints(6400, points, 3));
    TEST_ASSERT_EQUAL_INT32(4000, ScaleAlongPoints(20000, points, 3));

    // A single point, and none at all
    TEST_ASSERT_EQUAL_INT32(0, ScaleAlongPoints(9300, points, 1));
    TEST_ASSERT_EQUAL_INT32(0, ScaleAlongPoints(9300, nullptr, 0));
}

void test_mcp4728_multi_write(void)
{
    uint8_t bytes[3];

    Mcp4728MultiWrite(0, 0, bytes);
    TEST_ASSERT_EQUAL_HEX8(0x40, bytes[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00, bytes[1]);
    TEST_ASSERT_EQUAL_HEX8(0x00, bytes[2]);

    Mcp4728MultiWrite(1, 0x0ABC, bytes);
    TEST_ASSERT_EQUAL_HEX8(0x42, bytes[0]);
    TEST_ASSERT_EQUAL_HEX8(0x0A, bytes[1]);
    TEST_ASSERT_EQUAL_HEX8(0xBC, bytes[2]);

    Mcp4728MultiWrite(2, 4095, bytes);
    TEST_ASSERT_EQUAL_HEX8(0x44, bytes[0]);
    TEST_ASSERT_EQUAL_HEX8(0x0F, bytes[1]);
    TEST_ASSERT_EQUAL_HEX8(0xFF, bytes[2]);

    // Too large a value must not reach the reference, power down or gain bits
    Mcp4728MultiWrite(3, 0xFFFF, bytes);
    TEST_ASSERT_EQUAL_HEX8(0x46, bytes[0]);
    TEST_ASSERT_EQUAL_HEX8(0x0F, bytes[1]);
    TEST_ASSERT_EQUAL_HEX8(0xFF, bytes[2]);
}

// --- ButtonBank --------------------------------------------------------------

void test_button_fires_once_while_held(void)
{
    ButtonBank bank(40);

    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x01, 0));   // seen, not yet stable
    TEST_ASSERT_EQUAL_UINT8(0x01, bank.Update(0x01, 50)); // stable -> fires

    // Holding the button must not fire again (this used to repeat every 200 ms)
    for (uint32_t t = 100; t < 5000; t += 50)
        TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x01, t));

    TEST_ASSERT_EQUAL_UINT8(0x01, bank.Held());
}

void test_button_fires_again_after_release(void)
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

void test_button_bounce_is_ignored(void)
{
    ButtonBank bank(40);

    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x01, 0));
    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x00, 10));
    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x01, 20));
    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x00, 30));
    TEST_ASSERT_EQUAL_UINT8(0, bank.Update(0x00, 100));
    TEST_ASSERT_EQUAL_UINT8(0, bank.Held());
}

void test_button_repeat_only_for_masked_buttons(void)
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

void test_button_long_press_reported_once(void)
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

void test_button_works_across_millis_overflow(void)
{
    ButtonBank bank(40);

    uint32_t t = 0xFFFFFFF0u;
    bank.Update(0x01, t);
    TEST_ASSERT_EQUAL_UINT8(0x01, bank.Update(0x01, t + 50)); // wrapped around
}

void test_lowest_bit(void)
{
    TEST_ASSERT_EQUAL_INT(-1, LowestBit(0));
    TEST_ASSERT_EQUAL_INT(0, LowestBit(0x01));
    TEST_ASSERT_EQUAL_INT(3, LowestBit(0x18));
    TEST_ASSERT_EQUAL_INT(7, LowestBit(0x80));
}

// --- Channel relays ----------------------------------------------------------

void test_relay_outputs_channels(void)
{
    TEST_ASSERT_EQUAL_HEX8(0x03, RelayOutputs(1, false));
    TEST_ASSERT_EQUAL_HEX8(0x0C, RelayOutputs(2, false));
    TEST_ASSERT_EQUAL_HEX8(0x30, RelayOutputs(3, false));
}

void test_relay_outputs_antenna_is_independent_of_channel(void)
{
    TEST_ASSERT_EQUAL_HEX8(0x40, RelayOutputs(0, true));
    TEST_ASSERT_EQUAL_HEX8(0x4C, RelayOutputs(2, true));
}

void test_relay_outputs_unknown_channel_switches_nothing(void)
{
    TEST_ASSERT_EQUAL_HEX8(0x00, RelayOutputs(0, false));
    TEST_ASSERT_EQUAL_HEX8(0x00, RelayOutputs(4, false));   // the former fourth channel is the antenna now
    TEST_ASSERT_EQUAL_HEX8(0x00, RelayOutputs(255, false));
}

// --- AM antenna --------------------------------------------------------------

void test_antenna_capacitance(void)
{
    TEST_ASSERT_EQUAL_UINT32(7000, AntennaCapacitance(0));
    TEST_ASSERT_EQUAL_UINT32(7095, AntennaCapacitance(1));
    TEST_ASSERT_EQUAL_UINT32(590585, AntennaCapacitance(6143));
}

void test_resonant_inductance(void)
{
    // 1000 kHz with 84 pF: 301.6 uH
    TEST_ASSERT_UINT32_WITHIN(1, 302, ResonantInductance(1000, 84000));
    // 531 kHz with 300 pF: 299.5 uH
    TEST_ASSERT_UINT32_WITHIN(1, 300, ResonantInductance(531, 300000));
}

void test_resonant_inductance_without_values(void)
{
    TEST_ASSERT_EQUAL_UINT32(0, ResonantInductance(0, 84000));
    TEST_ASSERT_EQUAL_UINT32(0, ResonantInductance(1000, 0));
}

// --- ICY metadata ------------------------------------------------------------

void test_parse_stream_title(void)
{
    char title[64];

    TEST_ASSERT_TRUE(ParseStreamTitle("StreamTitle='Artist - Song';StreamUrl='';", title, sizeof(title)));
    TEST_ASSERT_EQUAL_STRING("Artist - Song", title);
}

void test_parse_stream_title_with_apostrophe(void)
{
    char title[64];

    TEST_ASSERT_TRUE(ParseStreamTitle("StreamTitle='Don't Stop';", title, sizeof(title)));
    TEST_ASSERT_EQUAL_STRING("Don't Stop", title);
}

void test_parse_stream_title_missing(void)
{
    char title[64];

    TEST_ASSERT_FALSE(ParseStreamTitle("StreamUrl='http://x';", title, sizeof(title)));
    TEST_ASSERT_EQUAL_STRING("", title);
}

void test_parse_stream_title_truncates(void)
{
    char title[8];

    TEST_ASSERT_TRUE(ParseStreamTitle("StreamTitle='0123456789';", title, sizeof(title)));
    TEST_ASSERT_EQUAL_STRING("0123456", title);
}

void test_icy_passthrough_without_metadata(void)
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

void test_icy_strips_metadata_and_reports_title(void)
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

void test_icy_works_byte_by_byte_and_in_place(void)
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

void test_icy_oversized_metadata_block_does_not_overflow(void)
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

void test_icy_reset_clears_title(void)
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

// --- Display text ------------------------------------------------------------

void test_display_ascii_plain_text(void)
{
    char out[32];
    TEST_ASSERT_EQUAL_UINT32(7, ToDisplayAscii("HR-Info", out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("HR-Info", out);
}

void test_display_ascii_umlauts(void)
{
    char out[64];
    ToDisplayAscii("M\xC3\xBCnchen \xC3\x84rger Gru\xC3\x9F \xC3\x96l", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("Muenchen Aerger Gruss Oel", out);
}

void test_display_ascii_accents_and_unknown(void)
{
    char out[64];
    // "Café" + euro sign (3 bytes) + emoji (4 bytes)
    ToDisplayAscii("Caf\xC3\xA9 \xE2\x82\xAC \xF0\x9F\x8E\xB5!", out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("Cafe ? ?!", out);
}

void test_display_ascii_truncates_safely(void)
{
    char out[5];
    size_t len = ToDisplayAscii("\xC3\xBC\xC3\xBC\xC3\xBC", out, sizeof(out));
    TEST_ASSERT_EQUAL_UINT32(4, len);
    TEST_ASSERT_EQUAL_STRING("ueue", out);
}

void test_display_ascii_broken_utf8(void)
{
    char out[16];
    ToDisplayAscii("a\xC3", out, sizeof(out));   // sequence cut off at the end
    TEST_ASSERT_EQUAL_STRING("a", out);

    ToDisplayAscii("a\x80" "b", out, sizeof(out)); // stray continuation byte
    TEST_ASSERT_EQUAL_STRING("ab", out);

    ToDisplayAscii(NULL, out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("", out);
}

// --- SnapToRaster ------------------------------------------------------------

void test_snap_to_raster(void)
{
    TEST_ASSERT_EQUAL_UINT16(783, SnapToRaster(783, 9, 300, 3500));   // already on the raster
    TEST_ASSERT_EQUAL_UINT16(783, SnapToRaster(785, 9, 300, 3500));
    TEST_ASSERT_EQUAL_UINT16(792, SnapToRaster(788, 9, 300, 3500));
    TEST_ASSERT_EQUAL_UINT16(6000, SnapToRaster(6002, 5, 5500, 6500));
    TEST_ASSERT_EQUAL_UINT16(1234, SnapToRaster(1234, 1, 300, 3500)); // no raster
}

void test_snap_to_raster_stays_inside_band(void)
{
    TEST_ASSERT_EQUAL_UINT16(306, SnapToRaster(301, 9, 300, 3500));   // 297 would be below the band
    TEST_ASSERT_EQUAL_UINT16(270, SnapToRaster(279, 9, 150, 275));    // 279 would be above the band
    TEST_ASSERT_EQUAL_UINT16(152, SnapToRaster(152, 9, 151, 152));    // band without a channel
}

// --- StepOnRaster ------------------------------------------------------------

void test_step_on_raster_from_a_channel(void)
{
    TEST_ASSERT_EQUAL_INT32(10400, StepOnRaster(10390, 10, 1));
    TEST_ASSERT_EQUAL_INT32(10380, StepOnRaster(10390, 10, -1));
    TEST_ASSERT_EQUAL_INT32(10420, StepOnRaster(10390, 10, 3));
    TEST_ASSERT_EQUAL_INT32(774, StepOnRaster(783, 9, -1));
}

void test_step_on_raster_from_between_channels(void)
{
    // The first step lands on the neighbouring channel
    TEST_ASSERT_EQUAL_INT32(10400, StepOnRaster(10393, 10, 1));
    TEST_ASSERT_EQUAL_INT32(10390, StepOnRaster(10393, 10, -1));
    TEST_ASSERT_EQUAL_INT32(10410, StepOnRaster(10393, 10, 2));
    TEST_ASSERT_EQUAL_INT32(10380, StepOnRaster(10393, 10, -2));
    TEST_ASSERT_EQUAL_INT32(792, StepOnRaster(785, 9, 1));
    TEST_ASSERT_EQUAL_INT32(783, StepOnRaster(785, 9, -1));
}

void test_step_on_raster_without_raster(void)
{
    TEST_ASSERT_EQUAL_INT32(10394, StepOnRaster(10393, 1, 1));
    TEST_ASSERT_EQUAL_INT32(10391, StepOnRaster(10393, 1, -2));
    TEST_ASSERT_EQUAL_INT32(-2, StepOnRaster(1, 1, -3));     // the caller wraps into the band
    TEST_ASSERT_EQUAL_INT32(10393, StepOnRaster(10393, 10, 0));
}

// --- RdsClockTimeToUtc -------------------------------------------------------

void test_rds_clock_time(void)
{
    // 2026-12-18 21:14 UTC, Modified Julian Date 61392
    int64_t utc = 0;
    TEST_ASSERT_TRUE(RdsClockTimeToUtc(0x4001, 0xDFA1, 0x5380, utc));
    TEST_ASSERT_TRUE(utc == 1797628440LL);
}

void test_rds_clock_time_rejects_other_groups_and_nonsense(void)
{
    int64_t utc = 0;
    TEST_ASSERT_FALSE(RdsClockTimeToUtc(0x2001, 0xDFA1, 0x5380, utc)); // group 2A (radio text)
    TEST_ASSERT_FALSE(RdsClockTimeToUtc(0x4801, 0xDFA1, 0x5380, utc)); // group 4B
    TEST_ASSERT_FALSE(RdsClockTimeToUtc(0x4001, 0xDFA1, 0x8380, utc)); // hour 24
    TEST_ASSERT_FALSE(RdsClockTimeToUtc(0x4001, 0xDFA1, 0x5F00, utc)); // minute 60
    TEST_ASSERT_FALSE(RdsClockTimeToUtc(0x4000, 0x0002, 0x0000, utc)); // date before 1970
}

// --- Station presets ---------------------------------------------------------

void test_station_name(void)
{
    TEST_ASSERT_TRUE(RadioLogic::ValidStationName("HR-Info"));
    TEST_ASSERT_TRUE(RadioLogic::ValidStationName("1234567890123456789012345678901234567890"));   // 40
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName("12345678901234567890123456789012345678901")); // 41
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName(""));
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName("   "));
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName("a\nb"));
    TEST_ASSERT_FALSE(RadioLogic::ValidStationName(NULL));
}

void test_station_name_counts_characters_not_bytes(void)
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

void test_stream_url(void)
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

void test_stream_url_length_limit(void)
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

static CatalogEntry catalogEntry(uint16_t freq, uint8_t rssi, uint8_t snr, const char *name)
{
    CatalogEntry e;
    e.freq = freq;
    e.rssi = rssi;
    e.snr = snr;
    memset(e.name, 0, sizeof(e.name));
    memcpy(e.name, name, strlen(name) > 8 ? 8 : strlen(name));
    return e;
}

void test_catalog_roundtrip(void)
{
    CatalogEntry in[2] = {catalogEntry(8930, 45, 30, "NDR 2"), catalogEntry(10390, 20, 8, "BAYERN 3")};
    uint8_t buffer[64];

    size_t size = CatalogPack(in, 2, 1797600000UL, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL(6 + 2 * 12, size);

    CatalogEntry out[4];
    uint32_t time = 0;
    TEST_ASSERT_EQUAL(2, CatalogUnpack(buffer, size, 8790, 10800, out, 4, time));
    TEST_ASSERT_EQUAL_UINT32(1797600000UL, time);
    TEST_ASSERT_EQUAL_UINT16(8930, out[0].freq);
    TEST_ASSERT_EQUAL_UINT8(45, out[0].rssi);
    TEST_ASSERT_EQUAL_UINT8(30, out[0].snr);
    TEST_ASSERT_EQUAL_MEMORY("NDR 2\0\0\0", out[0].name, 8);
    TEST_ASSERT_EQUAL_UINT16(10390, out[1].freq);
    TEST_ASSERT_EQUAL_MEMORY("BAYERN 3", out[1].name, 8);

    // An empty catalogue is a catalogue, too
    size = CatalogPack(NULL, 0, 7, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL(6, size);
    TEST_ASSERT_EQUAL(0, CatalogUnpack(buffer, size, 8790, 10800, out, 4, time));
    TEST_ASSERT_EQUAL_UINT32(7, time);
}

void test_catalog_storage_format(void)
{
    CatalogEntry in[1] = {catalogEntry(0x2A3B, 1, 2, "AB")};
    uint8_t buffer[18];

    TEST_ASSERT_EQUAL(18, CatalogPack(in, 1, 0x11223344UL, buffer, sizeof(buffer)));

    const uint8_t expected[18] = {1, 1, 0x44, 0x33, 0x22, 0x11, 0x3B, 0x2A, 1, 2, 'A', 'B', 0, 0, 0, 0, 0, 0};
    TEST_ASSERT_EQUAL_MEMORY(expected, buffer, 18);

    // Too small a buffer writes nothing
    TEST_ASSERT_EQUAL(0, CatalogPack(in, 1, 0, buffer, 17));
}

void test_catalog_rejects_damaged_data(void)
{
    CatalogEntry in[1] = {catalogEntry(9000, 1, 2, "X")};
    uint8_t buffer[18];
    CatalogEntry out[2];
    uint32_t time = 99;

    CatalogPack(in, 1, 5, buffer, sizeof(buffer));

    TEST_ASSERT_EQUAL(-1, CatalogUnpack(NULL, 18, 0, 65535, out, 2, time));
    TEST_ASSERT_EQUAL(-1, CatalogUnpack(buffer, 5, 0, 65535, out, 2, time));
    // Length does not match the count
    TEST_ASSERT_EQUAL(-1, CatalogUnpack(buffer, 17, 0, 65535, out, 2, time));
    TEST_ASSERT_EQUAL_UINT32(0, time);

    buffer[0] = 2; // unknown format
    TEST_ASSERT_EQUAL(-1, CatalogUnpack(buffer, 18, 0, 65535, out, 2, time));
}

void test_catalog_drops_entries_outside_band_and_beyond_limit(void)
{
    CatalogEntry in[4] = {catalogEntry(100, 1, 1, ""), catalogEntry(8800, 2, 2, ""), catalogEntry(9000, 3, 3, ""),
                          catalogEntry(9100, 4, 4, "")};
    uint8_t buffer[6 + 4 * 12];
    CatalogEntry out[2];
    uint32_t time;

    size_t size = CatalogPack(in, 4, 0, buffer, sizeof(buffer));

    TEST_ASSERT_EQUAL(2, CatalogUnpack(buffer, size, 8790, 10800, out, 2, time));
    TEST_ASSERT_EQUAL_UINT16(8800, out[0].freq);
    TEST_ASSERT_EQUAL_UINT16(9000, out[1].freq);
}

void test_rds_name_to_utf8(void)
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

void test_preset_frequency(void)
{
    TEST_ASSERT_TRUE(RadioLogic::ValidPresetFrequency(0, 8790, 10800));
    TEST_ASSERT_TRUE(RadioLogic::ValidPresetFrequency(8790, 8790, 10800));
    TEST_ASSERT_TRUE(RadioLogic::ValidPresetFrequency(10800, 8790, 10800));
    TEST_ASSERT_FALSE(RadioLogic::ValidPresetFrequency(8789, 8790, 10800));
    TEST_ASSERT_FALSE(RadioLogic::ValidPresetFrequency(10801, 8790, 10800));
    TEST_ASSERT_FALSE(RadioLogic::ValidPresetFrequency(70000, 150, 279));
}

// --- Design of the web pages ---------------------------------------------------

void test_theme_names(void)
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

// --- Debug switch (clock button 7, latching) -----------------------------------

void test_debug_switch_is_on_while_button_7_is_latched(void)
{
    // Port byte of the clock button expander: 0 = pressed, button 7 is bit 6
    TEST_ASSERT_TRUE(DebugSwitchOn(true, 0xBF));
    TEST_ASSERT_FALSE(DebugSwitchOn(true, 0xFF));

    // The other buttons do not matter
    TEST_ASSERT_TRUE(DebugSwitchOn(true, 0xA0));
    TEST_ASSERT_FALSE(DebugSwitchOn(true, 0x40));
}

void test_debug_switch_is_off_if_the_expander_does_not_answer(void)
{
    // Whatever stands in the byte then: a failed read is never "pressed"
    TEST_ASSERT_FALSE(DebugSwitchOn(false, 0x00));
    TEST_ASSERT_FALSE(DebugSwitchOn(false, 0xBF));
}

void test_rescue_button_wins_over_the_debug_switch(void)
{
    // Button 8 (bit 7) is the rescue mode, the smaller of the two
    TEST_ASSERT_FALSE(DebugSwitchOn(true, 0x3F));
}

void test_mode_switch_restarts_after_it_stayed_in_the_other_position(void)
{
    ModeSwitch sw(false, 1000);

    TEST_ASSERT_FALSE(sw.Update(true, false, 100));
    TEST_ASSERT_FALSE(sw.Update(true, true, 200));
    TEST_ASSERT_FALSE(sw.Update(true, true, 1199));
    TEST_ASSERT_TRUE(sw.Update(true, true, 1200));
}

void test_mode_switch_works_in_both_directions(void)
{
    // Started in debug mode, switch released
    ModeSwitch sw(true, 1000);

    TEST_ASSERT_FALSE(sw.Update(true, true, 0));
    TEST_ASSERT_FALSE(sw.Update(true, false, 500));
    TEST_ASSERT_TRUE(sw.Update(true, false, 1500));
}

void test_mode_switch_starts_again_after_a_bounce(void)
{
    ModeSwitch sw(false, 1000);

    TEST_ASSERT_FALSE(sw.Update(true, true, 0));
    TEST_ASSERT_FALSE(sw.Update(true, false, 900));
    TEST_ASSERT_FALSE(sw.Update(true, true, 950));
    TEST_ASSERT_FALSE(sw.Update(true, true, 1900));
    TEST_ASSERT_TRUE(sw.Update(true, true, 1950));
}

void test_mode_switch_does_not_count_failed_reads(void)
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

void test_mode_switch_survives_the_millis_overflow(void)
{
    ModeSwitch sw(false, 1000);

    TEST_ASSERT_FALSE(sw.Update(true, true, 0xFFFFFE00u));
    TEST_ASSERT_FALSE(sw.Update(true, true, 0x00000100u));
    TEST_ASSERT_TRUE(sw.Update(true, true, 0x000001E8u));
}

// --- Dial --------------------------------------------------------------------

void test_dial_steps(void)
{
    TEST_ASSERT_EQUAL_INT32(0, DialSteps(0));
    TEST_ASSERT_EQUAL_INT32(1, DialSteps(1));
    TEST_ASSERT_EQUAL_INT32(-1, DialSteps(-4));
    TEST_ASSERT_EQUAL_INT32(1, DialSteps(9));
    TEST_ASSERT_EQUAL_INT32(2, DialSteps(10));
    TEST_ASSERT_EQUAL_INT32(-3, DialSteps(-15));
}

// --- Timers ------------------------------------------------------------------

void test_interval_timer(void)
{
    IntervalTimer timer(100);
    timer.Restart(1000);

    TEST_ASSERT_FALSE(timer.Due(1100));
    TEST_ASSERT_TRUE(timer.Due(1101));
    TEST_ASSERT_FALSE(timer.Due(1102));
    TEST_ASSERT_TRUE(timer.Due(1350));
    TEST_ASSERT_FALSE(timer.Due(1450));
}

void test_interval_timer_survives_the_millis_overflow(void)
{
    IntervalTimer timer(100);
    timer.Restart(0xFFFFFFF0u);

    TEST_ASSERT_FALSE(timer.Due(0x00000010u));
    TEST_ASSERT_TRUE(timer.Due(0x00000055u));
}

void test_one_shot_timer_fires_once(void)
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

void test_one_shot_timer_stays_off_for_weeks(void)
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

void test_one_shot_timer_survives_the_millis_overflow(void)
{
    OneShotTimer timer;
    timer.Schedule(0xFFFFFFF0u, 100);

    TEST_ASSERT_FALSE(timer.Take(0xFFFFFFFFu));
    TEST_ASSERT_FALSE(timer.Take(0x00000053u));
    TEST_ASSERT_TRUE(timer.Take(0x00000054u));
}

void test_plausible_time(void)
{
    TEST_ASSERT_FALSE(PlausibleTime(0));
    TEST_ASSERT_FALSE(PlausibleTime(EarliestPlausibleTime));
    TEST_ASSERT_TRUE(PlausibleTime(EarliestPlausibleTime + 1));
}

int main(int, char **)
{
    UNITY_BEGIN();

    RUN_TEST(test_wrap_index_previous_from_first_goes_to_last);
    RUN_TEST(test_wrap_index_next_from_last_goes_to_first);
    RUN_TEST(test_wrap_index_inside_range_is_unchanged);
    RUN_TEST(test_wrap_index_empty_list);

    RUN_TEST(test_wrap_frequency_inside_band);
    RUN_TEST(test_wrap_frequency_above_band_continues_at_bottom);
    RUN_TEST(test_wrap_frequency_below_band_continues_at_top);
    RUN_TEST(test_wrap_frequency_zero_preset_lands_in_band);
    RUN_TEST(test_wrap_frequency_negative_step_below_zero);
    RUN_TEST(test_wrap_frequency_degenerate_band);

    RUN_TEST(test_step_on_raster_from_a_channel);
    RUN_TEST(test_step_on_raster_from_between_channels);
    RUN_TEST(test_step_on_raster_without_raster);
    RUN_TEST(test_snap_to_raster);
    RUN_TEST(test_snap_to_raster_stays_inside_band);
    RUN_TEST(test_rds_clock_time);
    RUN_TEST(test_rds_clock_time_rejects_other_groups_and_nonsense);

    RUN_TEST(test_marquee_interval_short_text);
    RUN_TEST(test_marquee_interval_long_text_does_not_underflow);
    RUN_TEST(test_marquee_interval_boundary);

    RUN_TEST(test_scale_to_duty);

    RUN_TEST(test_button_fires_once_while_held);
    RUN_TEST(test_button_fires_again_after_release);
    RUN_TEST(test_button_bounce_is_ignored);
    RUN_TEST(test_button_repeat_only_for_masked_buttons);
    RUN_TEST(test_button_long_press_reported_once);
    RUN_TEST(test_button_works_across_millis_overflow);
    RUN_TEST(test_lowest_bit);

    RUN_TEST(test_relay_outputs_channels);
    RUN_TEST(test_relay_outputs_antenna_is_independent_of_channel);
    RUN_TEST(test_relay_outputs_unknown_channel_switches_nothing);

    RUN_TEST(test_antenna_capacitance);
    RUN_TEST(test_resonant_inductance);
    RUN_TEST(test_resonant_inductance_without_values);

    RUN_TEST(test_parse_stream_title);
    RUN_TEST(test_parse_stream_title_with_apostrophe);
    RUN_TEST(test_parse_stream_title_missing);
    RUN_TEST(test_parse_stream_title_truncates);
    RUN_TEST(test_icy_passthrough_without_metadata);
    RUN_TEST(test_icy_strips_metadata_and_reports_title);
    RUN_TEST(test_icy_works_byte_by_byte_and_in_place);
    RUN_TEST(test_icy_oversized_metadata_block_does_not_overflow);
    RUN_TEST(test_icy_reset_clears_title);

    RUN_TEST(test_display_ascii_plain_text);
    RUN_TEST(test_display_ascii_umlauts);
    RUN_TEST(test_display_ascii_accents_and_unknown);
    RUN_TEST(test_display_ascii_truncates_safely);
    RUN_TEST(test_display_ascii_broken_utf8);

    RUN_TEST(test_station_name);
    RUN_TEST(test_station_name_counts_characters_not_bytes);
    RUN_TEST(test_stream_url);
    RUN_TEST(test_stream_url_length_limit);
    RUN_TEST(test_preset_frequency);
    RUN_TEST(test_catalog_roundtrip);
    RUN_TEST(test_catalog_storage_format);
    RUN_TEST(test_catalog_rejects_damaged_data);
    RUN_TEST(test_catalog_drops_entries_outside_band_and_beyond_limit);
    RUN_TEST(test_rds_name_to_utf8);
    RUN_TEST(test_theme_names);
    RUN_TEST(test_scale_to_range);
    RUN_TEST(test_scale_along_points);
    RUN_TEST(test_mcp4728_multi_write);
    RUN_TEST(test_debug_switch_is_on_while_button_7_is_latched);
    RUN_TEST(test_debug_switch_is_off_if_the_expander_does_not_answer);
    RUN_TEST(test_rescue_button_wins_over_the_debug_switch);
    RUN_TEST(test_mode_switch_restarts_after_it_stayed_in_the_other_position);
    RUN_TEST(test_mode_switch_works_in_both_directions);
    RUN_TEST(test_mode_switch_starts_again_after_a_bounce);
    RUN_TEST(test_mode_switch_does_not_count_failed_reads);
    RUN_TEST(test_mode_switch_survives_the_millis_overflow);

    RUN_TEST(test_dial_steps);
    RUN_TEST(test_interval_timer);
    RUN_TEST(test_interval_timer_survives_the_millis_overflow);
    RUN_TEST(test_one_shot_timer_fires_once);
    RUN_TEST(test_one_shot_timer_stays_off_for_weeks);
    RUN_TEST(test_one_shot_timer_survives_the_millis_overflow);
    RUN_TEST(test_plausible_time);

    return UNITY_END();
}
