#include "SignalStorage.h"

#define SIGNALS_DIR "/signals"
#define CONFIG_FILE "/config.json"

SignalStorage::SignalStorage()
    : initialized(false), nextId(1) {
}

bool SignalStorage::begin() {
    if (!LittleFS.begin(true)) {  // Format on fail
        Serial.println("[Storage] LittleFS mount failed");
        return false;
    }

    // Create signals directory if it doesn't exist
    if (!LittleFS.exists(SIGNALS_DIR)) {
        LittleFS.mkdir(SIGNALS_DIR);
    }

    // Load next ID
    loadNextId();

    initialized = true;
    Serial.print("[Storage] Initialized. Signals: ");
    Serial.println(getSignalCount());

    return true;
}

String SignalStorage::generateId() {
    char id[16];
    snprintf(id, sizeof(id), "sig_%03d", nextId++);
    saveNextId();
    return String(id);
}

String SignalStorage::getSignalPath(const String& id) {
    return String(SIGNALS_DIR) + "/" + id + ".json";
}

bool SignalStorage::loadNextId() {
    // Ensure config file exists without generating noisy open errors on first boot.
    File file = LittleFS.open(CONFIG_FILE, "a");
    if (!file) return false;
    file.close();

    file = LittleFS.open(CONFIG_FILE, "r");
    if (!file) return false;

    if (file.size() == 0) {
        file.close();
        nextId = 1;
        return saveNextId();
    }

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, file);
    file.close();

    if (error) {
        nextId = 1;
        return saveNextId();
    }

    nextId = doc["nextId"] | 1;
    return true;
}

bool SignalStorage::saveNextId() {
    File file = LittleFS.open(CONFIG_FILE, "w");
    if (!file) return false;

    JsonDocument doc;
    doc["nextId"] = nextId;
    serializeJson(doc, file);
    file.close();

    return true;
}

bool SignalStorage::saveSignal(const Signal& signal, const String& name, String& outId) {
    if (!initialized) return false;

    outId = generateId();
    String path = getSignalPath(outId);

    File file = LittleFS.open(path, "w");
    if (!file) {
        Serial.println("[Storage] Failed to create file");
        return false;
    }

    // Create JSON document
    // Size: base + timings array (4 bytes per timing * count)
    size_t docSize = 1024 + (signal.count * 8);
    JsonDocument doc;

    doc["id"] = outId;
    doc["name"] = name;
    doc["frequency"] = signal.frequency;
    doc["pulseCount"] = signal.count;
    doc["savedAt"] = millis();  // Use millis as we don't have RTC

    // Add timings array
    JsonArray timings = doc["timings"].to<JsonArray>();
    for (uint16_t i = 0; i < signal.count; i++) {
        timings.add(signal.timings[i]);
    }

    // Write to file
    size_t written = serializeJson(doc, file);
    file.close();

    if (written == 0) {
        LittleFS.remove(path);
        return false;
    }

    Serial.print("[Storage] Saved signal: ");
    Serial.print(outId);
    Serial.print(" (");
    Serial.print(signal.count);
    Serial.println(" pulses)");

    return true;
}

bool SignalStorage::loadSignal(const String& id, Signal& outSignal, String& outName) {
    if (!initialized) return false;

    String path = getSignalPath(id);
    if (!LittleFS.exists(path)) {
        Serial.print("[Storage] Signal not found: ");
        Serial.println(id);
        return false;
    }

    File file = LittleFS.open(path, "r");
    if (!file) return false;

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, file);
    file.close();

    if (error) {
        Serial.print("[Storage] JSON parse error: ");
        Serial.println(error.c_str());
        return false;
    }

    // Extract data
    outName = doc["name"].as<String>();
    outSignal.frequency = doc["frequency"] | RF_FREQUENCY;
    outSignal.count = doc["pulseCount"] | 0;
    outSignal.capturedAt = doc["savedAt"] | 0;

    // Extract timings
    JsonArray timings = doc["timings"];
    uint16_t i = 0;
    for (JsonVariant v : timings) {
        if (i >= MAX_SIGNAL_TIMINGS) break;
        outSignal.timings[i++] = v.as<uint32_t>();
    }
    outSignal.count = i;

    Serial.print("[Storage] Loaded signal: ");
    Serial.print(id);
    Serial.print(" (");
    Serial.print(outSignal.count);
    Serial.println(" pulses)");

    return true;
}

bool SignalStorage::deleteSignal(const String& id) {
    if (!initialized) return false;

    String path = getSignalPath(id);
    if (!LittleFS.exists(path)) {
        return false;
    }

    bool result = LittleFS.remove(path);
    if (result) {
        Serial.print("[Storage] Deleted: ");
        Serial.println(id);
    }

    return result;
}

bool SignalStorage::renameSignal(const String& id, const String& newName) {
    if (!initialized) return false;

    Signal signal;
    String oldName;

    if (!loadSignal(id, signal, oldName)) {
        return false;
    }

    // Update the file with new name
    String path = getSignalPath(id);
    File file = LittleFS.open(path, "w");
    if (!file) return false;

    JsonDocument doc;
    doc["id"] = id;
    doc["name"] = newName;
    doc["frequency"] = signal.frequency;
    doc["pulseCount"] = signal.count;
    doc["savedAt"] = signal.capturedAt;

    JsonArray timings = doc["timings"].to<JsonArray>();
    for (uint16_t i = 0; i < signal.count; i++) {
        timings.add(signal.timings[i]);
    }

    serializeJson(doc, file);
    file.close();

    return true;
}

std::vector<SignalInfo> SignalStorage::listSignals() {
    std::vector<SignalInfo> signals;

    if (!initialized) return signals;

    File root = LittleFS.open(SIGNALS_DIR);
    if (!root || !root.isDirectory()) {
        return signals;
    }

    File file = root.openNextFile();
    while (file) {
        if (!file.isDirectory()) {
            String filename = file.name();
            if (filename.endsWith(".json")) {
                // Parse file to get signal info
                JsonDocument doc;
                DeserializationError error = deserializeJson(doc, file);

                if (!error) {
                    SignalInfo info;
                    info.id = doc["id"].as<String>();
                    info.name = doc["name"].as<String>();
                    info.pulseCount = doc["pulseCount"] | 0;
                    info.frequency = doc["frequency"] | RF_FREQUENCY;
                    info.savedAt = doc["savedAt"] | 0;
                    signals.push_back(info);
                }
            }
        }
        file.close();
        file = root.openNextFile();
    }
    root.close();

    return signals;
}

int SignalStorage::getSignalCount() {
    return listSignals().size();
}

size_t SignalStorage::getTotalBytes() {
    return LittleFS.totalBytes();
}

size_t SignalStorage::getUsedBytes() {
    return LittleFS.usedBytes();
}
