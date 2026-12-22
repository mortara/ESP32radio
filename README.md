# ESP32radio

A ESP32 based Radio. Take a look at my homepage for more details.
https://www.mortara.org/allgemein/esp32-radio/

# Components

The main components are :

- A Lolin S3 ESP32 as main controller
- A NE5532 base pre-amplifier module
- A 2 x 50W amplifier module to drive the main speakers
- A Si4735 for FM/AM reception
- A VS1053 to play internet radio streams
- A HD44780 LCD for clock and status information on the right side
- A MAX7219 8 x 32 LED matrix display for current station and frequency on the left
- A 8 channel magnet relais for input switching: two relais per sound channel (P0 to P5),
  relais P6 connects the wire antenna to the AM input of the tuner on shortwave, P7 is free
- A 4 channel magnet relais for speaker switching
- 2 x PCF8574 io expander
- A DS3231 real time clock module
- A INA219 module to measure current power consumption
- A BMP180 temperature sensor to measure the temp on the pre-amplifiers bridge rectifiers
- A small fan to cool down the bridge rectifiers if they get too hot
- A 220V to 18V transformer as main power source
- Several LED, cables, switches etc

# Wiring

ESP  |   Device                 |         Lolin S3 Pin
-----|--------------------------|--------------------
1    |                           |
2    |   Si4735 RST               |      47
3    |                            |
4    |  VS1053 DREQ               |     15
5    |  VS1053 MP3_CS             |     16
6    |                            |
7   |                            |
8   |                            |
9   |                            |
10   |                            |
11   |                            |
12   |                            |
13   |  Freq. display Data        |     8
14   |  Freq. display Clock       |     3
15   |  Freq. display CS          |     46
16   |  VS1053 XDCS               |     4
17   |  VS1053 SD_CS              |     5
18   |  VS1053 CLOCK              |     6
19   |  VS1053 MISO               |     7
20   |                            |
21   |  I2C 1 SDA                 |     42
22   |  I2C 1 SCL                 |     41
23   |  VS1053 MOSI               |     18
24   |                            |
25   |                            |
26   |                            |
27   |  Speaker Relais            |     21
28   |  Fan                       |     10
29   |                            |
30   |                            |
31   |                            |
32   |  I2C 2 SDA                 |     39
33   |  I2C 2 SCL                 |     40
34   |  Rotary encoder cw         |     45
35   |  Rotary encoder ccw        |     48
36   |                            |
37   |                            |
38   |                            |
39   |  Rotary encoder button     |     14
40   |                            |

All pin assignments and I2C addresses are defined in one place: `include/pins.h`.

# Analog meters

The three meters of the front are driven by an MCP4728 DAC (I2C address 0x60, on
either bus), each through a small circuit that scales 0 V..supply voltage to the meter:

Output | Meter     | Shows
-------|-----------|------
VA     | frequency (right) | position in the band, following the printed scales
VB     | signal (left)     | field strength of the station (tuner), WiFi level (internet radio)
VC     | tuning (middle)   | FM: how far the dial is off the station, in the middle when tuned exactly
VD     | tuning, other end | always half the supply voltage

The tuning meter has its zero in the middle of the scale and needs both polarities.
It is therefore connected between VC and VD, not to ground; neither of its terminals
may touch ground or the chassis.

Trim them with `Meters::*_DAC_START` / `*_DAC_END` in `include/pins.h`. The FM
scale is not evenly divided, `Meters::FREQUENCY_FM_SCALE` holds single marks of it. The command
`m` holds all three at the start, the middle and the end of their scales for that.

# I2C devices

Bus | Address | Device
----|---------|-------
1   | 0x11    | Si4735
1   | 0x20    | Clock buttons (PCF8574)
1   | 0x27    | Clock display (HD44780)
1   | 0x40    | INA219
1   | 0x68    | DS3231 RTC
1   | 0x77    | BMP180
2   | 0x21    | Preselect LEDs (PCF8574)
2   | 0x22    | Tuner buttons (PCF8574)
2   | 0x23    | Preselect buttons (PCF8574)
2   | 0x24    | Channel relais (PCF8574)
2   | 0x25    | Channel buttons (PCF8574)
1 or 2 | 0x60 | MCP4728 (analog meters)

# Building

The project is built with [PlatformIO](https://platformio.org/). Platform and all
libraries are pinned to fixed versions in `platformio.ini`, so a build gives the
same result every time. To update one, change its tag / commit hash there.

    pio run -e lolins3                 # build
    pio run -e lolins3 -t upload       # flash over USB
    pio run -e lolins3_ota -t upload   # flash over WiFi

## Passwords

Without a password anyone in the network can flash the device and use its web
interface. To set one, copy `include/secrets.example.h` to `include/secrets.h`
(ignored by git) and define one of these there:

- `ADMIN_PASSWORD` (needs pmCommonLib 1.1.0 or newer): device password for the
  web interface including WebSerial, OTA and the WiFi setup access point. User
  name `admin`. It can be changed later on the device's **Security** page.
- `OTA_PASSWORD`: protects OTA only.

For uploads over WiFi PlatformIO takes the password from the environment
variable `RADIO_PASSWORD`, so it never ends up in git:

    $env:RADIO_PASSWORD = '...'; pio run -e lolins3_ota -t upload

## Web interface

`http://<radio>/` shows the radio as a receiver front panel: display, tuning
scale, meters and everything that is also sent to Home Assistant, plus keys for
all functions. `http://<radio>/stations` edits the station keys. The pages are
`web/index.html` and `web/stations.html` with their scripts and styles in the
folders of the same name; `web/common/` belongs to both. `tools/build_web.py` runs
before every build and makes one file of each page, which is linked into the
firmware (`board_build.embed_txtfiles`). Only the station search uses the internet.
Opened straight from disk the pages run with demo data, which is handy while
changing them.
It talks to the firmware through `GET /api/state` and `POST /api/cmd`, see
`include/webui.hpp`. The library's settings pages stay at `/config/`.

## Debug page

`/config/debug.html` (tab "Debug" of the settings pages, needs pmCommonLib 1.2.0 or
newer) shows every I2C device on both buses with live data, the SPI devices and all
GPIO pins. The radio registers its hardware for it in `src/debughardware.cpp`. Useful
to tell the five PCF8574 apart: press a button and watch which bit flips.

- **Normal operation:** the radio plays, the page only looks. The tuner, the BMP180
  and the VS1053 are not read (their drivers would be disturbed).
- **Debug mode:** entered with the button on the page, for one start, or with
  clock button 7, which latches: the radio restarts about a second after the
  button changed and stays in debug mode as long as it is in. The radio
  itself stays off: no buttons, no sound, the displays only say "DEBUG". Speaker relay off, fan on.
  All devices can be read. After "Allow writing" the station LEDs, the channel relays
  (click a pin), the meters (sliders) and free GPIO pins can be set; buttons cannot.
  Any restart leads back to normal operation, unless button 7 is latched.

The DAC of the meters (MCP4728) is registered on bus 2. On bus 1 it works as well,
but the page then lists it there as "not registered" and as missing on bus 2.
The page is only reachable while the radio gets as far as its web server.

## Rescue mode

Hold clock button 8 while switching the radio on: only WiFi and OTA are started,
so a broken firmware can be replaced over the air. Button 8 wins over button 7.

## Tests

The hardware independent logic (button debouncing, frequency wrap-around, ICY
metadata parser, text conversion for the displays, timers) lives in `lib/RadioLogic` and
is tested on the PC:

    pio test -e native

This needs a C++ compiler (g++) on the PC.

# Software structure

Three tasks share the work:

Task    | Core | Does
--------|------|-----
Main loop | 1  | Buttons, displays, tuner, sensors - everything on the I2C buses
Network | 0    | WiFi, MQTT, OTA, web server, station list download, NTP
Audio   | 0    | Reads the internet radio stream and feeds the VS1053

An object is used by one task only. To have another task do something, a function
is posted to its queue (`UiQueue`, `NetQueue`, see `include/taskqueue.hpp`).

The audio sources (tuner, internet radio, aux input) implement the `Player`
interface in `include/player.hpp`; the `Radio` class only talks to the active one.

Where to find what:

Part | Files (`include/*.hpp` with the matching `.cpp`)
-----|------
Radio | `src/radio.cpp` (start, main loop, commands, inputs), `src/radio_web.cpp` (web pages), `src/radio_mqtt.cpp` (Home Assistant)
Network | `network_task`, `mqtt_state` (publishing), `webui` (web server)
Tuner | `fmtuner4735` (the player), `tuner_receiver` (chip), `tuner_bands`, `tuner_store` (saved settings), `station_seeker`, `band_scanner`, `rds_receiver`, `tuning_dial` (rotary encoder)
Internet radio | `internetradio` (the player), `stream_player` (audio task), `station_search`, `station_directory` (radio-browser.info), `station`
Front panel | `port_expander` (PCF8574) with the buttons, LEDs and relays built on it, `clock_display`, `frequency_display`, `dacindicator` (meters)
Logic without hardware | `lib/RadioLogic`, one header per topic, all included by `radio_logic.h`

# Commands

Commands can be typed into the serial console or the web console. The front panel
buttons trigger the same commands. They are defined in `include/commands.hpp`.

Key | Command
----|--------
a b c d e f | Input LW, MW, SW1, SW2, SW3, FM
g   | Input AUX
h   | Input internet radio
1-8 | Preset
u / z | Tuner: scan up / down. Internet radio: next / previous station of the search
t   | Tuner: stop scan. Internet radio: station search on / off
o / i | Tuner: small step up / down. Internet radio: next / previous category
I / O | Tuner: big step up / down. Internet radio: next / previous country
+ / - | Volume
B   | Test tone (internet radio)
s   | Speaker on / off
p / P | More / less power saving
x / X | Fan on / off
n   | Set the clock from the internet (also happens after start and once a day)
j / J | Sensor info / device info
w   | WiFi info
v / V | WiFi connect / disconnect
L   | Loop time
m   | Meter test: next step
D   | Scan both I2C buses
q   | Restart

The rotary encoder tunes the frequency in tuner mode and sets the volume in
internet radio mode. In tuner mode its button changes between coarse steps
(the channel raster: 100 kHz on FM, 9 kHz on LW and MW, 5 kHz on SW) and fine
steps (10 kHz on FM, 1 kHz on AM). FM starts coarse, the AM bands start fine.
With the "save preset" switch on, a newly tuned frequency or
station is stored to the selected preset.
