#ifndef DEBUGHARDWARE_H
#define DEBUGHARDWARE_H

// Tells the debug page of pmCommonLib what the radio consists of: both I2C
// buses and the devices on them, the SPI devices and the names of all pins.
// Call it before pmCommonLib.Setup(). Does nothing with a library version
// that has no debug page.
void RegisterDebugHardware();

// Clock button 7 latches. While it is in, the radio runs in debug mode, also
// across restarts. SetupDebugSwitch() looks at it once (before
// pmCommonLib.Setup(), after RegisterDebugHardware()); WatchDebugSwitch()
// belongs into the main loop and restarts the radio about a second after the
// button changed, in both directions. If the expander does not answer, the
// button counts as released. Button 8 (rescue mode) wins over button 7.
void SetupDebugSwitch();
void WatchDebugSwitch();

#endif
