// Host tests for lib/RadioLogic.  Run with:  pio test -e native

#include "tests.h"

void setUp(void) {}
void tearDown(void) {}

int main(int, char **)
{
    UNITY_BEGIN();

    run_numbers_tests();
    run_tuning_tests();
    run_display_tests();
    run_meters_tests();
    run_buttons_tests();
    run_relays_tests();
    run_icy_tests();
    run_rds_tests();
    run_stations_tests();
    run_band_catalog_tests();
    run_theme_tests();
    run_mode_switch_tests();
    run_timers_tests();

    return UNITY_END();
}
