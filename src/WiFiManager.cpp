#include "WiFiManager.h"
#include <cstring>

const char* WiFiManager::CREDENTIALS_FILE = "/wifi.json";

WiFiManager::WiFiManager()
    : apMode(false), lastReconnectAttempt(0) {
}

bool WiFiManager::begin() {
    WiFi.persistent(false);
    WiFi.setSleep(false);
    WiFi.disconnect(true, true);
    delay(150);

    if (!WiFi.mode(WIFI_STA)) {
        Serial.println("[WiFi] Failed to set STA mode");
#if WIFI_AP_FALLBACK_ENABLED
        return startAP();
#else
        return false;
#endif
    }

    WiFi.setHostname(WIFI_HOSTNAME);

    String ssid;
    String password;

    if (strlen(WIFI_STA_SSID) > 0) {
        ssid = WIFI_STA_SSID;
        password = WIFI_STA_PASSWORD;
        Serial.println("[WiFi] Using configured STA credentials");
    } else if (loadCredentials(ssid, password) && ssid.length() > 0) {
        Serial.println("[WiFi] Using saved STA credentials");
    }

    if (ssid.length() == 0) {
        Serial.println("[WiFi] No STA credentials configured");
#if WIFI_AP_FALLBACK_ENABLED
        return startAP();
#else
        return false;
#endif
    }

    stationSSID = ssid;
    stationPassword = password;

    if (connectStation(stationSSID, stationPassword, WIFI_CONNECT_TIMEOUT_MS)) {
        return true;
    }

#if WIFI_AP_FALLBACK_ENABLED
    Serial.println("[WiFi] Falling back to AP mode");
    return startAP();
#else
    return false;
#endif
}

void WiFiManager::loop() {
    if (apMode || stationSSID.length() == 0 || WiFi.status() == WL_CONNECTED) {
        return;
    }

    unsigned long now = millis();
    if (now - lastReconnectAttempt >= WIFI_RECONNECT_INTERVAL_MS) {
        lastReconnectAttempt = now;
        Serial.println("[WiFi] STA disconnected, reconnecting...");
        connectStation(stationSSID, stationPassword, WIFI_CONNECT_TIMEOUT_MS);
    }
}

bool WiFiManager::startAP() {
#if !WIFI_AP_FALLBACK_ENABLED
    Serial.println("[WiFi] AP fallback is disabled");
    return false;
#endif

    if (!WiFi.mode(WIFI_AP)) {
        Serial.println("[WiFi] Failed to switch to AP mode");
        return false;
    }

    constexpr uint8_t apChannel = 1;
    bool openNetwork = strlen(WIFI_AP_PASSWORD) < 8;

    Serial.print("[WiFi] Starting AP: ");
    Serial.println(WIFI_AP_SSID);
    Serial.print("[WiFi] AP security: ");
    Serial.println(openNetwork ? "OPEN" : "WPA2");

    bool started = false;
    if (openNetwork) {
        started = WiFi.softAP(WIFI_AP_SSID, nullptr, apChannel, 0, 4);
    } else {
        started = WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASSWORD, apChannel, 0, 4);
    }

    if (!started) {
        Serial.println("[WiFi] Failed to start AP");
        apMode = false;
        currentSSID = "";
        return false;
    }

    apMode = true;
    currentSSID = WIFI_AP_SSID;

    Serial.print("[WiFi] AP channel: ");
    Serial.println(WiFi.channel());
    if (!openNetwork) {
        Serial.print("[WiFi] AP password: ");
        Serial.println(WIFI_AP_PASSWORD);
    }
    Serial.print("[WiFi] AP IP: ");
    Serial.println(WiFi.softAPIP());
    Serial.print("[WiFi] AP MAC: ");
    Serial.println(WiFi.softAPmacAddress());

    return true;
}

bool WiFiManager::connectToWiFi(const String& ssid, const String& password) {
    stationSSID = ssid;
    stationPassword = password;

    Serial.print("[WiFi] Connecting to ");
    Serial.println(ssid);

    if (!WiFi.mode(WIFI_STA)) {
        Serial.println("[WiFi] Failed to switch to STA mode");
        return false;
    }

    saveCredentials(ssid, password);
    if (connectStation(ssid, password, WIFI_CONNECT_TIMEOUT_MS)) {
        return true;
    }

#if WIFI_AP_FALLBACK_ENABLED
    Serial.println("[WiFi] Connection failed, falling back to AP mode");
    return startAP();
#else
    return false;
#endif
}

bool WiFiManager::isConnected() const {
    return WiFi.status() == WL_CONNECTED;
}

IPAddress WiFiManager::getIP() const {
    if (apMode) {
        return WiFi.softAPIP();
    }
    return WiFi.localIP();
}

String WiFiManager::getSSID() const {
    return currentSSID;
}

int WiFiManager::getRSSI() const {
    if (apMode) return 0;
    return WiFi.RSSI();
}

bool WiFiManager::saveCredentials(const String& ssid, const String& password) {
    File file = LittleFS.open(CREDENTIALS_FILE, "w");
    if (!file) return false;

    JsonDocument doc;
    doc["ssid"] = ssid;
    doc["password"] = password;

    serializeJson(doc, file);
    file.close();

    Serial.println("[WiFi] Credentials saved");
    return true;
}

bool WiFiManager::loadCredentials(String& ssid, String& password) {
    if (!LittleFS.exists(CREDENTIALS_FILE)) {
        return false;
    }

    File file = LittleFS.open(CREDENTIALS_FILE, "r");
    if (!file) return false;

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, file);
    file.close();

    if (error) return false;

    ssid = doc["ssid"].as<String>();
    password = doc["password"].as<String>();

    return true;
}

bool WiFiManager::clearCredentials() {
    if (LittleFS.exists(CREDENTIALS_FILE)) {
        return LittleFS.remove(CREDENTIALS_FILE);
    }
    return true;
}

bool WiFiManager::connectStation(const String& ssid, const String& password, uint32_t timeoutMs) {
    if (ssid.length() == 0) {
        return false;
    }

    Serial.print("[WiFi] Connecting STA to ");
    Serial.println(ssid);

    WiFi.disconnect(false, false);
    delay(100);
    WiFi.begin(ssid.c_str(), password.c_str());

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < timeoutMs) {
        delay(500);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() != WL_CONNECTED) {
        Serial.print("[WiFi] STA connect failed. Status=");
        Serial.println(static_cast<int>(WiFi.status()));
        return false;
    }

    apMode = false;
    currentSSID = ssid;
    Serial.print("[WiFi] STA connected. IP: ");
    Serial.println(WiFi.localIP());
    return true;
}
