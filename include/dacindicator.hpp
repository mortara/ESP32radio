#include <Arduino.h>
#include "pmCommonLib.hpp"
#include <radio_logic.h>

#ifndef DACINDICATOR_H
#define DACINDICATOR_H

// Analog panel meter on one output of the MCP4728 (MeterDac, mcp4728.hpp).
// Without the chip the meter only tracks its value.
class DACIndicator
{
    private:
        const char *_name = "";
        int8_t _channel = -1;

        // The values shown at the start and the end of the scale
        int32_t _min = 0;
        int32_t _max = 255;
        int32_t _current = 0;

        // DAC values (0..4095) that put the needle on the start and the end
        // of the scale. Start may be the larger one.
        uint16_t _dacStart = 0;
        uint16_t _dacEnd = 4095;

        // Marks of a scale that is not evenly divided, instead of start and end
        const RadioLogic::ScalePoint *_points = nullptr;
        size_t _pointCount = 0;

        uint16_t _dac = 0;          // what the output was last set to
        bool _written = false;      // ... and whether the chip took it

    public:
        void Setup(const char *name, int channel, int32_t minvalue, int32_t maxvalue, int32_t startvalue, uint16_t dacStart, uint16_t dacEnd);
        void SetValue(int32_t val);
        // Evenly divided scale from min to max
        void SetRange(int32_t min, int32_t max);

        // Scale given by its marks. The points have to stay in memory.
        void SetScale(const RadioLogic::ScalePoint *points, size_t count);

        // Needle to the start of the scale
        void Rest() { SetValue(_min); }

        // Sends the value to the DAC if that changes the output
        void Update();
        void DisplayInfo();
};

extern DACIndicator FrequencyIndicator;
extern DACIndicator SignalIndicator;
extern DACIndicator TuningIndicator;

// Starts the MCP4728 on whichever of the two buses it is connected to and
// sets up the three meters.
void SetupMeters(TwoWire *bus1, TwoWire *bus2);

// For trimming: every call moves all meters on, to the start, the middle and
// the end of their scales, and then back to their values.
void MeterTestNext();

void DisplayMeterInfo();

#endif
