// One test_<topic>.cpp for each topic of lib/RadioLogic. Each has one function
// that runs its tests, called by test_main.cpp.

#ifndef TESTS_H
#define TESTS_H

#include <unity.h>
#include <radio_logic.h>

using namespace RadioLogic;

void run_numbers_tests(void);
void run_tuning_tests(void);
void run_display_tests(void);
void run_meters_tests(void);
void run_buttons_tests(void);
void run_relays_tests(void);
void run_icy_tests(void);
void run_rds_tests(void);
void run_stations_tests(void);
void run_band_catalog_tests(void);
void run_theme_tests(void);
void run_mode_switch_tests(void);
void run_timers_tests(void);

#endif
