// Copy this file to "secrets.h" (same folder) and fill in your values.
// secrets.h is ignored by git, so the values stay on your machine.

#ifndef SECRETS_H
#define SECRETS_H

// Device password (user name "admin"). Needs pmCommonLib 1.1.0 or newer.
// It protects the web interface including WebSerial, firmware updates over
// WiFi (OTA) and the access point of the WiFi setup. 8 to 63 characters.
// It is only the initial password: one saved on the device's "Security"
// page replaces it. The same password has to be given to PlatformIO, see
// "upload_flags" of [env:lolins3_ota] in platformio.ini.
//
// #define ADMIN_PASSWORD "choose-your-own"

// Password for firmware updates over WiFi (OTA) only. Used when no device
// password is active. Without any password anyone in the network can flash
// the device.
//
// #define OTA_PASSWORD "choose-your-own"

#endif
