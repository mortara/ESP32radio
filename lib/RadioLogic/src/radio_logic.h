// Hardware independent logic of the radio.
//
// Everything in here is plain C++ without any Arduino dependency, so it can be
// unit tested on the host:  pio test -e native
//
// This header brings in all of it. Each topic has a header of its own.

#ifndef RADIO_LOGIC_H
#define RADIO_LOGIC_H

#include "radio_logic/band_catalog.hpp"
#include "radio_logic/buttons.hpp"
#include "radio_logic/clock_time.hpp"
#include "radio_logic/display_text.hpp"
#include "radio_logic/icy_parser.hpp"
#include "radio_logic/meters.hpp"
#include "radio_logic/mode_switch.hpp"
#include "radio_logic/numbers.hpp"
#include "radio_logic/rds.hpp"
#include "radio_logic/relays.hpp"
#include "radio_logic/stations.hpp"
#include "radio_logic/theme.hpp"
#include "radio_logic/timers.hpp"
#include "radio_logic/tuning.hpp"

#endif
