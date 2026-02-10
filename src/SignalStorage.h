#ifndef SIGNAL_STORAGE_H
#define SIGNAL_STORAGE_H

#include <Arduino.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <vector>
#include "config.h"
#include "SignalCapture.h"

// Stored signal info (lightweight for listing)
struct SignalInfo {
    String id;
    String name;
    uint16_t pulseCount;
    float frequency;
    uint32_t savedAt;
};

class SignalStorage {
public:
    SignalStorage();

    bool begin();

    // CRUD operations
    bool saveSignal(const Signal& signal, const String& name, String& outId);
    bool loadSignal(const String& id, Signal& outSignal, String& outName);
    bool deleteSignal(const String& id);
    bool renameSignal(const String& id, const String& newName);

    // Listing
    std::vector<SignalInfo> listSignals();
    int getSignalCount();

    // Storage info
    size_t getTotalBytes();
    size_t getUsedBytes();

private:
    bool initialized;
    int nextId;

    String generateId();
    String getSignalPath(const String& id);
    bool loadNextId();
    bool saveNextId();
};

#endif // SIGNAL_STORAGE_H
