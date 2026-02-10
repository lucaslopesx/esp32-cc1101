#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include <Arduino.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include "config.h"
#include "RFModule.h"
#include "SignalCapture.h"
#include "SignalReplay.h"
#include "SignalStorage.h"

class WebServer {
public:
    WebServer();

    void begin(RFModule* rf, SignalCapture* capture,
               SignalReplay* replay, SignalStorage* storage);

private:
    AsyncWebServer* server;
    AsyncWebSocket* ws;

    RFModule* rfModule;
    SignalCapture* signalCapture;
    SignalReplay* signalReplay;
    SignalStorage* signalStorage;

    // Handlers
    void setupRoutes();

    // API handlers
    void handleGetSignals(AsyncWebServerRequest* request);
    void handleGetSignal(AsyncWebServerRequest* request);
    void handleDeleteSignal(AsyncWebServerRequest* request);
    void handleStartCapture(AsyncWebServerRequest* request);
    void handleStopCapture(AsyncWebServerRequest* request);
    void handleCaptureStatus(AsyncWebServerRequest* request);
    void handleReplay(AsyncWebServerRequest* request);
    void handleGetStatus(AsyncWebServerRequest* request);

    // WebSocket
    void onWsEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
                   AwsEventType type, void* arg, uint8_t* data, size_t len);
    void broadcastStatus();

    // Temporary signal storage for capture
    Signal capturedSignal;
    bool hasCapturedSignal;
};

#endif // WEB_SERVER_H
