#include "WebServer.h"
#include <WiFi.h>

WebServer::WebServer()
    : server(nullptr), ws(nullptr), rfModule(nullptr),
      signalCapture(nullptr), signalReplay(nullptr), signalStorage(nullptr),
      hasCapturedSignal(false) {
}

void WebServer::begin(RFModule* rf, SignalCapture* capture,
                      SignalReplay* replay, SignalStorage* storage) {
    rfModule = rf;
    signalCapture = capture;
    signalReplay = replay;
    signalStorage = storage;

    server = new AsyncWebServer(WEB_SERVER_PORT);
    ws = new AsyncWebSocket("/ws");

    // WebSocket event handler
    ws->onEvent([this](AsyncWebSocket* server, AsyncWebSocketClient* client,
                       AwsEventType type, void* arg, uint8_t* data, size_t len) {
        this->onWsEvent(server, client, type, arg, data, len);
    });
    server->addHandler(ws);

    DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", "*");
    DefaultHeaders::Instance().addHeader("Access-Control-Allow-Methods", "GET,POST,DELETE,OPTIONS");
    DefaultHeaders::Instance().addHeader("Access-Control-Allow-Headers", "Content-Type, Authorization");

    setupRoutes();

    server->begin();
    Serial.println("[WebServer] Started on port " + String(WEB_SERVER_PORT));
}

void WebServer::setupRoutes() {
    server->on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "application/json",
                      "{\"service\":\"rf-capture-api\",\"status\":\"ok\"}");
    });

    server->on("^\\/api\\/.*$", HTTP_OPTIONS, [](AsyncWebServerRequest* request) {
        request->send(204);
    });

    // API: Get all signals
    server->on("/api/signals", HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleGetSignals(request);
    });

    // API: Get single signal
    server->on("^\\/api\\/signals\\/([a-z0-9_]+)$", HTTP_GET,
               [this](AsyncWebServerRequest* request) {
        handleGetSignal(request);
    });

    // API: Delete signal
    server->on("^\\/api\\/signals\\/([a-z0-9_]+)$", HTTP_DELETE,
               [this](AsyncWebServerRequest* request) {
        handleDeleteSignal(request);
    });

    // API: Start capture
    server->on("/api/capture/start", HTTP_POST,
               [this](AsyncWebServerRequest* request) {
        handleStartCapture(request);
    });

    // API: Stop capture
    server->on("/api/capture/stop", HTTP_POST,
               [this](AsyncWebServerRequest* request) {
        handleStopCapture(request);
    });

    // API: Capture status
    server->on("/api/capture/status", HTTP_GET,
               [this](AsyncWebServerRequest* request) {
        handleCaptureStatus(request);
    });

    // API: Save captured signal
    server->on("/api/capture/save", HTTP_POST,
               [this](AsyncWebServerRequest* request) {
        // Get name from query parameter
        String name = request->hasParam("name") ?
                      request->getParam("name")->value() : "Untitled";

        if (!hasCapturedSignal || capturedSignal.count < 2) {
            request->send(400, "application/json",
                         "{\"error\":\"No valid signal captured\"}");
            return;
        }

        String id;
        if (signalStorage->saveSignal(capturedSignal, name, id)) {
            hasCapturedSignal = false;
            JsonDocument doc;
            doc["success"] = true;
            doc["id"] = id;
            doc["name"] = name;

            String response;
            serializeJson(doc, response);
            request->send(200, "application/json", response);
        } else {
            request->send(500, "application/json",
                         "{\"error\":\"Failed to save signal\"}");
        }
    });

    // API: Replay signal
    server->on("^\\/api\\/replay\\/([a-z0-9_]+)$", HTTP_POST,
               [this](AsyncWebServerRequest* request) {
        handleReplay(request);
    });

    // API: System status
    server->on("/api/status", HTTP_GET,
               [this](AsyncWebServerRequest* request) {
        handleGetStatus(request);
    });

    // 404 handler
    server->onNotFound([](AsyncWebServerRequest* request) {
        request->send(404, "application/json", "{\"error\":\"Not found\"}");
    });
}

void WebServer::handleGetSignals(AsyncWebServerRequest* request) {
    std::vector<SignalInfo> signals = signalStorage->listSignals();

    JsonDocument doc;
    JsonArray arr = doc["signals"].to<JsonArray>();

    for (const auto& sig : signals) {
        JsonObject obj = arr.add<JsonObject>();
        obj["id"] = sig.id;
        obj["name"] = sig.name;
        obj["pulseCount"] = sig.pulseCount;
        obj["frequency"] = sig.frequency;
    }

    String response;
    serializeJson(doc, response);
    request->send(200, "application/json", response);
}

void WebServer::handleGetSignal(AsyncWebServerRequest* request) {
    String id = request->pathArg(0);

    Signal signal;
    String name;

    if (!signalStorage->loadSignal(id, signal, name)) {
        request->send(404, "application/json", "{\"error\":\"Signal not found\"}");
        return;
    }

    JsonDocument doc;
    doc["id"] = id;
    doc["name"] = name;
    doc["frequency"] = signal.frequency;
    doc["pulseCount"] = signal.count;

    JsonArray timings = doc["timings"].to<JsonArray>();
    for (uint16_t i = 0; i < signal.count; i++) {
        timings.add(signal.timings[i]);
    }

    String response;
    serializeJson(doc, response);
    request->send(200, "application/json", response);
}

void WebServer::handleDeleteSignal(AsyncWebServerRequest* request) {
    String id = request->pathArg(0);

    if (signalStorage->deleteSignal(id)) {
        request->send(200, "application/json", "{\"success\":true}");
    } else {
        request->send(404, "application/json", "{\"error\":\"Signal not found\"}");
    }
}

void WebServer::handleStartCapture(AsyncWebServerRequest* request) {
    if (signalCapture->isCapturing()) {
        request->send(400, "application/json",
                     "{\"error\":\"Already capturing\"}");
        return;
    }

    hasCapturedSignal = false;

    if (signalCapture->startCapture()) {
        request->send(200, "application/json", "{\"success\":true}");
    } else {
        request->send(500, "application/json",
                     "{\"error\":\"Failed to start capture\"}");
    }
}

void WebServer::handleStopCapture(AsyncWebServerRequest* request) {
    if (!signalCapture->isCapturing()) {
        request->send(400, "application/json",
                     "{\"error\":\"Not capturing\"}");
        return;
    }

    capturedSignal = signalCapture->stopCapture();
    hasCapturedSignal = capturedSignal.count > 0;

    JsonDocument doc;
    doc["success"] = true;
    doc["pulseCount"] = capturedSignal.count;
    doc["valid"] = capturedSignal.count >= 10;

    String response;
    serializeJson(doc, response);
    request->send(200, "application/json", response);
}

void WebServer::handleCaptureStatus(AsyncWebServerRequest* request) {
    JsonDocument doc;

    doc["capturing"] = signalCapture->isCapturing();
    doc["pulseCount"] = signalCapture->getCurrentPulseCount();
    doc["duration"] = signalCapture->getCaptureDuration();
    doc["complete"] = signalCapture->isSignalComplete();
    doc["hasCaptured"] = hasCapturedSignal;

    if (hasCapturedSignal) {
        doc["capturedPulses"] = capturedSignal.count;
    }

    String response;
    serializeJson(doc, response);
    request->send(200, "application/json", response);
}

void WebServer::handleReplay(AsyncWebServerRequest* request) {
    String id = request->pathArg(0);

    Signal signal;
    String name;

    if (!signalStorage->loadSignal(id, signal, name)) {
        request->send(404, "application/json", "{\"error\":\"Signal not found\"}");
        return;
    }

    // Get repetitions from query parameter (default 3)
    int reps = REPLAY_REPETITIONS;
    if (request->hasParam("reps")) {
        reps = request->getParam("reps")->value().toInt();
        if (reps < 1) reps = 1;
        if (reps > 10) reps = 10;
    }

    if (signalReplay->replay(signal, reps)) {
        request->send(200, "application/json", "{\"success\":true}");
    } else {
        request->send(500, "application/json",
                     "{\"error\":\"Replay failed\"}");
    }
}

void WebServer::handleGetStatus(AsyncWebServerRequest* request) {
    JsonDocument doc;

    doc["rfReady"] = rfModule->isReady();
    doc["frequency"] = rfModule->getFrequency();
    doc["capturing"] = signalCapture->isCapturing();
    doc["replaying"] = signalReplay->isReplaying();
    doc["signalCount"] = signalStorage->getSignalCount();
    doc["storageUsed"] = signalStorage->getUsedBytes();
    doc["storageTotal"] = signalStorage->getTotalBytes();
    doc["freeHeap"] = ESP.getFreeHeap();
    doc["ssid"] = WiFi.SSID();
    doc["ip"] = WiFi.localIP().toString();
    doc["rssi"] = WiFi.RSSI();
    doc["wifiConnected"] = WiFi.status() == WL_CONNECTED;

    String response;
    serializeJson(doc, response);
    request->send(200, "application/json", response);
}

void WebServer::onWsEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
                          AwsEventType type, void* arg, uint8_t* data, size_t len) {
    switch (type) {
        case WS_EVT_CONNECT:
            Serial.printf("[WS] Client #%u connected\n", client->id());
            break;
        case WS_EVT_DISCONNECT:
            Serial.printf("[WS] Client #%u disconnected\n", client->id());
            break;
        case WS_EVT_DATA: {
            // Handle incoming messages if needed
            AwsFrameInfo* info = (AwsFrameInfo*)arg;
            if (info->opcode == WS_TEXT) {
                data[len] = 0;
                Serial.printf("[WS] Received: %s\n", (char*)data);
            }
            break;
        }
        default:
            break;
    }
}

void WebServer::broadcastStatus() {
    if (!ws || ws->count() == 0) return;

    JsonDocument doc;
    doc["type"] = "status";
    doc["capturing"] = signalCapture->isCapturing();
    doc["pulseCount"] = signalCapture->getCurrentPulseCount();
    doc["complete"] = signalCapture->isSignalComplete();

    String message;
    serializeJson(doc, message);
    ws->textAll(message);
}
