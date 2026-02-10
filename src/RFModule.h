#ifndef RF_MODULE_H
#define RF_MODULE_H

#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>
#include "config.h"

class RFModule {
public:
    RFModule();

    bool begin();
    bool isReady() const { return initialized; }

    // Mode switching
    bool startReceive();
    bool standby();

    // Direct mode for raw capture/replay
    bool startDirectReceive();
    bool startDirectTransmit();

    // Configuration
    bool setFrequency(float freq);
    float getFrequency() const { return frequency; }

    // Access to radio for advanced operations
    CC1101* getRadio() { return radio; }

    // Pin access
    int getGDO0Pin() const { return CC1101_GDO0; }
    int getGDO2Pin() const { return CC1101_GDO2; }

private:
    SPIClass* spi;
    Module* module;
    CC1101* radio;
    bool initialized;
    float frequency;

    bool configureForOOK();
};

#endif // RF_MODULE_H
