#include "speaker.hpp"
#include "driver/gpio.h"


Speaker::Speaker(int pin)
{
    _relaispin = pin;

    pmLogging.LogLn("Setup speaker");

    // Set the level first so the relais does not click on when the pin becomes
    // an output. Not with digitalWrite(): it does nothing on a pin that is not
    // an output yet, the pin then started low and the relais switched on.
    gpio_set_level((gpio_num_t)_relaispin, 1);
    pinMode(_relaispin, OUTPUT);
    digitalWrite(_relaispin, HIGH);
    _onoff = false;
}

void Speaker::TurnOn()
{
    pmLogging.LogLn("Speaker ON");
    //GPIO.out 
    digitalWrite(_relaispin, LOW);
    _onoff = true;
}

void Speaker::TurnOff()
{
    pmLogging.LogLn("Speaker OFF");
    digitalWrite(_relaispin, HIGH);
    _onoff = false;
}

void Speaker::Toggle()
{
    if(_onoff)
        TurnOff();
    else
        TurnOn();
}
