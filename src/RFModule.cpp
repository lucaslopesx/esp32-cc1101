#include "RFModule.h"

RFModule::RFModule()
    : spi(nullptr), module(nullptr), radio(nullptr),
      initialized(false), frequency(RF_FREQUENCY) {
}

bool RFModule::begin() {
    // Initialize SPI with custom pins
    spi = new SPIClass(HSPI);
    spi->begin(CC1101_SPI_SCK, CC1101_SPI_MISO, CC1101_SPI_MOSI, CC1101_SPI_CS);

    // Create RadioLib module
    module = new Module(CC1101_SPI_CS, CC1101_GDO0, RADIOLIB_NC, CC1101_GDO2, *spi);
    radio = new CC1101(module);

    // Initialize CC1101
    Serial.print("[CC1101] Initializing at ");
    Serial.print(frequency);
    Serial.print(" MHz... ");

    int state = radio->begin(frequency);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print("failed, code ");
        Serial.println(state);
        return false;
    }

    // Configure for OOK modulation
    if (!configureForOOK()) {
        Serial.println("OOK config failed");
        return false;
    }

    initialized = true;
    Serial.println("success!");

    // Print chip info
    Serial.print("[CC1101] Chip version: 0x");
    Serial.println(radio->getChipVersion(), HEX);

    return true;
}

bool RFModule::configureForOOK() {
    int state;

    // Enable OOK modulation (ASK)
    state = radio->setOOK(true);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print("setOOK failed: ");
        Serial.println(state);
        return false;
    }

    // Set RX bandwidth
    state = radio->setRxBandwidth(RF_BANDWIDTH);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print("setRxBandwidth failed: ");
        Serial.println(state);
        return false;
    }

    // Set bit rate (not critical for raw capture)
    state = radio->setBitRate(4.8);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print("setBitRate failed: ");
        Serial.println(state);
        return false;
    }

    // Disable sync word filtering for raw capture
    state = radio->disableSyncWordFiltering();
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print("disableSyncWordFiltering failed: ");
        Serial.println(state);
        return false;
    }

    // Disable CRC filtering
    state = radio->setCrcFiltering(false);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print("setCrcFiltering failed: ");
        Serial.println(state);
        return false;
    }

    // Enable promiscuous mode
    state = radio->setPromiscuousMode(true);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print("setPromiscuousMode failed: ");
        Serial.println(state);
        return false;
    }

    // Set output power for transmission
    state = radio->setOutputPower(RF_POWER);
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print("setOutputPower failed: ");
        Serial.println(state);
        return false;
    }

    return true;
}

bool RFModule::startReceive() {
    if (!initialized) return false;
    int state = radio->startReceive();
    return state == RADIOLIB_ERR_NONE;
}

bool RFModule::standby() {
    if (!initialized) return false;
    int state = radio->standby();
    return state == RADIOLIB_ERR_NONE;
}

bool RFModule::startDirectReceive() {
    if (!initialized) return false;

    // Configure GDO0 as input for receiving asynchronous direct data.
    // RadioLib maps CC1101 receiveDirectAsync() data output to GDO0.
    pinMode(CC1101_GDO0, INPUT);

    // Enter asynchronous direct mode for receiving
    int state = radio->receiveDirectAsync();
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print("receiveDirectAsync failed: ");
        Serial.println(state);
        return false;
    }

    return true;
}

bool RFModule::startDirectTransmit() {
    if (!initialized) return false;

    // Configure GDO0 as output for transmitting modulation data
    pinMode(CC1101_GDO0, OUTPUT);
    digitalWrite(CC1101_GDO0, LOW);

    // Enter asynchronous direct mode for transmitting
    int state = radio->transmitDirectAsync();
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print("transmitDirectAsync failed: ");
        Serial.println(state);
        return false;
    }

    return true;
}

bool RFModule::setFrequency(float freq) {
    if (!initialized) return false;

    int state = radio->setFrequency(freq);
    if (state == RADIOLIB_ERR_NONE) {
        frequency = freq;
        return true;
    }
    return false;
}
