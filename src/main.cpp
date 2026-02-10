#include <Arduino.h>
#include "config.h"
#include "RFModule.h"
#include "SignalCapture.h"
#include "SignalReplay.h"
#include "SignalStorage.h"
#include "WiFiManager.h"
#include "WebServer.h"

RFModule rfModule;
SignalCapture signalCapture;
SignalReplay signalReplay;
SignalStorage signalStorage;
WiFiManager wifiManager;
WebServer webServer;

Signal lastCapturedSignal;
bool hasLastCapturedSignal = false;
String serialBuffer;

void printSerialHelp() {
    Serial.println("\n=== Serial Commands ===");
    Serial.println("help");
    Serial.println("status");
    Serial.println("capture start");
    Serial.println("capture stop");
    Serial.println("save <name>");
    Serial.println("list");
    Serial.println("replay <id> [reps]");
    Serial.println("delete <id>");
    Serial.println("wifi");
    Serial.println("=======================\n");
}

void printPrompt() {
    Serial.print("> ");
}

void printStatus() {
    Serial.println("--- Status ---");
    Serial.print("RF ready: ");
    Serial.println(rfModule.isReady() ? "yes" : "no");
    Serial.print("Frequency: ");
    Serial.println(rfModule.getFrequency());
    Serial.print("Capturing: ");
    Serial.println(signalCapture.isCapturing() ? "yes" : "no");
    Serial.print("Replaying: ");
    Serial.println(signalReplay.isReplaying() ? "yes" : "no");
    Serial.print("Stored signals: ");
    Serial.println(signalStorage.getSignalCount());
    Serial.print("WiFi connected: ");
    Serial.println(wifiManager.isConnected() ? "yes" : "no");
    Serial.print("IP: ");
    Serial.println(wifiManager.getIP());
}

void handleReplayCommand(const String& command) {
    String args = command.substring(7);
    args.trim();

    if (args.length() == 0) {
        Serial.println("Usage: replay <id> [reps]");
        return;
    }

    int split = args.indexOf(' ');
    String id = args;
    int reps = REPLAY_REPETITIONS;
    if (split > 0) {
        id = args.substring(0, split);
        String repsText = args.substring(split + 1);
        repsText.trim();
        int parsed = repsText.toInt();
        if (parsed >= 1 && parsed <= 10) {
            reps = parsed;
        }
    }

    Signal signal;
    String name;
    if (!signalStorage.loadSignal(id, signal, name)) {
        Serial.println("Signal not found");
        return;
    }

    Serial.print("Replaying: ");
    Serial.println(name);
    if (!signalReplay.replay(signal, reps)) {
        Serial.println("Replay failed");
    }
}

void handleSerialCommand(String command) {
    command.trim();
    if (command.length() == 0) {
        return;
    }

    if (command == "help") {
        printSerialHelp();
    } else if (command == "status") {
        printStatus();
    } else if (command == "capture start") {
        hasLastCapturedSignal = false;
        if (!signalCapture.startCapture()) {
            Serial.println("Failed to start capture");
        }
    } else if (command == "capture stop") {
        if (!signalCapture.isCapturing()) {
            Serial.println("Not capturing");
        } else {
            lastCapturedSignal = signalCapture.stopCapture();
            hasLastCapturedSignal = lastCapturedSignal.count > 0;
            Serial.print("Captured pulses: ");
            Serial.println(lastCapturedSignal.count);
            if (hasLastCapturedSignal) {
                Serial.println("Use: save <name>");
            }
        }
    } else if (command.startsWith("save ")) {
        if (!hasLastCapturedSignal || lastCapturedSignal.count < 2) {
            Serial.println("No captured signal to save");
        } else {
            String name = command.substring(5);
            name.trim();
            if (name.length() == 0) {
                name = "Untitled";
            }

            String id;
            if (signalStorage.saveSignal(lastCapturedSignal, name, id)) {
                Serial.print("Saved as ");
                Serial.println(id);
                hasLastCapturedSignal = false;
            } else {
                Serial.println("Save failed");
            }
        }
    } else if (command == "list") {
        std::vector<SignalInfo> signals = signalStorage.listSignals();
        if (signals.empty()) {
            Serial.println("No signals stored");
        } else {
            for (const auto& sig : signals) {
                Serial.print(sig.id);
                Serial.print(" | ");
                Serial.print(sig.name);
                Serial.print(" | pulses: ");
                Serial.print(sig.pulseCount);
                Serial.print(" | freq: ");
                Serial.println(sig.frequency);
            }
        }
    } else if (command.startsWith("replay ")) {
        handleReplayCommand(command);
    } else if (command.startsWith("delete ")) {
        String id = command.substring(7);
        id.trim();
        if (id.length() == 0) {
            Serial.println("Usage: delete <id>");
        } else if (signalStorage.deleteSignal(id)) {
            Serial.println("Deleted");
        } else {
            Serial.println("Delete failed");
        }
    } else if (command == "wifi") {
        Serial.print("WiFi connected: ");
        Serial.println(wifiManager.isConnected() ? "yes" : "no");
        Serial.print("SSID: ");
        Serial.println(wifiManager.getSSID());
        Serial.print("IP: ");
        Serial.println(wifiManager.getIP());
    } else {
        Serial.println("Unknown command. Type: help");
    }

    printPrompt();
}

void handleSerialInput() {
    while (Serial.available() > 0) {
        char c = static_cast<char>(Serial.read());
        if (c == '\r' || c == '\n') {
            if (serialBuffer.length() > 0) {
                handleSerialCommand(serialBuffer);
                serialBuffer = "";
            }
            continue;
        }

        if (c == '\b' || c == 127) {
            if (serialBuffer.length() > 0) {
                serialBuffer.remove(serialBuffer.length() - 1);
            }
            continue;
        }

        if (serialBuffer.length() < 200) {
            serialBuffer += c;
        }
    }
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n=== RF Signal Capture & Replay ===");

    // Initialize storage first
    Serial.print("Initializing storage... ");
    if (!signalStorage.begin()) {
        Serial.println("FAILED!");
    } else {
        Serial.println("OK");
    }

    // Initialize RF module
    Serial.print("Initializing CC1101... ");
    if (!rfModule.begin()) {
        Serial.println("FAILED!");
        Serial.println("Check your wiring!");
        while (1) {
            delay(1000);
        }
    }
    Serial.println("OK");

    // Initialize capture and replay modules
    signalCapture.begin(&rfModule);
    signalReplay.begin(&rfModule);

#if ENABLE_WIFI_API
    // Initialize WiFi
    Serial.print("Starting WiFi... ");
    if (!wifiManager.begin()) {
        Serial.println("FAILED!");
        Serial.println("WiFi STA not connected yet. Will retry in loop.");
    } else {
        Serial.println("OK");
        Serial.print("SSID: ");
        Serial.println(wifiManager.getSSID());
        Serial.print("IP: ");
        Serial.println(wifiManager.getIP());
    }

    // Initialize web server
    Serial.print("Starting web server... ");
    webServer.begin(&rfModule, &signalCapture, &signalReplay, &signalStorage);
    Serial.println("OK");
#else
    Serial.println("WiFi/API disabled. Using serial control only.");
#endif

    Serial.println("\n=== Ready ===");
#if ENABLE_WIFI_API
    Serial.println("API endpoints available under /api/*");
    if (wifiManager.isConnected()) {
        Serial.println("Status URL: http://" + wifiManager.getIP().toString() + "/api/status");
    } else {
        Serial.println("Status URL will be available after STA connects");
    }
#endif

    printSerialHelp();
    printPrompt();
}

void loop() {
    handleSerialInput();
#if ENABLE_WIFI_API
    wifiManager.loop();
#endif
    signalCapture.loop();
}
