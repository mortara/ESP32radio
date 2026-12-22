#include "tests.h"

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

static void test_catalog_roundtrip(void)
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

static void test_catalog_storage_format(void)
{
    CatalogEntry in[1] = {catalogEntry(0x2A3B, 1, 2, "AB")};
    uint8_t buffer[18];

    TEST_ASSERT_EQUAL(18, CatalogPack(in, 1, 0x11223344UL, buffer, sizeof(buffer)));

    const uint8_t expected[18] = {1, 1, 0x44, 0x33, 0x22, 0x11, 0x3B, 0x2A, 1, 2, 'A', 'B', 0, 0, 0, 0, 0, 0};
    TEST_ASSERT_EQUAL_MEMORY(expected, buffer, 18);

    // Too small a buffer writes nothing
    TEST_ASSERT_EQUAL(0, CatalogPack(in, 1, 0, buffer, 17));
}

static void test_catalog_rejects_damaged_data(void)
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

static void test_catalog_drops_entries_outside_band_and_beyond_limit(void)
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

void run_band_catalog_tests(void)
{
    RUN_TEST(test_catalog_roundtrip);
    RUN_TEST(test_catalog_storage_format);
    RUN_TEST(test_catalog_rejects_damaged_data);
    RUN_TEST(test_catalog_drops_entries_outside_band_and_beyond_limit);
}
