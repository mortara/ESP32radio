#include "menu.hpp"

String MenuClass::GetInfoPage(int page)
{
    switch(page)
    {
        case 0:
            return "Temp.: " + String(TemperatureSensor1.GetLastTemperatureReading(), 1) + " C";
        case 1:
            return "Curr.: " + String(PowerSensor.GetLastCurrentReading(), 1) + " mA";
        case 2:
            return WiFi.isConnected() ? "WIFI connected!" : "No WIFI!";
        default:
            return "";
    }
}

MenuClass Menu;
