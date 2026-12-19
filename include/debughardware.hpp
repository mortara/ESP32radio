#ifndef DEBUGHARDWARE_H
#define DEBUGHARDWARE_H

// Tells the debug page of pmCommonLib what the radio consists of: both I2C
// buses and the devices on them, the SPI devices and the names of all pins.
// Call it before pmCommonLib.Setup(). Does nothing with a library version
// that has no debug page.
void RegisterDebugHardware();

#endif
