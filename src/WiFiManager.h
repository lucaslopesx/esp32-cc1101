#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include "config.h"

class WiFiManager {
public:
    WiFiManager();

    bool begin();
    void loop();

    // Mode control
    bool startAP();
    bool connectToWiFi(const String& ssid, const String& password);
    bool isConnected() const;
    bool isAPMode() const { return apMode; }

    // Configuration
    bool saveCredentials(const String& ssid, const String& password);
    bool loadCredentials(String& ssid, String& password);
    bool clearCredentials();

    // Info
    IPAddress getIP() const;
    String getSSID() const;
    int getRSSI() const;

private:
    bool apMode;
    String currentSSID;
    String stationSSID;
    String stationPassword;
    unsigned long lastReconnectAttempt;

    bool connectStation(const String& ssid, const String& password, uint32_t timeoutMs);
    static const char* CREDENTIALS_FILE;
};

#endif // WIFI_MANAGER_H
