#ifndef SIGNAL_CAPTURE_H
#define SIGNAL_CAPTURE_H

#include <Arduino.h>
#include "config.h"
#include "RFModule.h"

// Signal data structure
struct Signal {
    uint32_t timings[MAX_SIGNAL_TIMINGS];
    uint16_t count;
    float frequency;
    uint32_t capturedAt;

    Signal() : count(0), frequency(RF_FREQUENCY), capturedAt(0) {}

    void clear() {
        count = 0;
        for (int i = 0; i < MAX_SIGNAL_TIMINGS; i++) {
            timings[i] = 0;
        }
    }
};

class SignalCapture {
public:
    SignalCapture();

    void begin(RFModule* rf);
    void loop();

    // Capture control
    bool startCapture();
    Signal stopCapture();
    bool isCapturing() const { return capturing; }
    bool isSignalComplete() const;

    // Status
    uint16_t getCurrentPulseCount() const;
    uint32_t getCaptureDuration() const;

private:
    RFModule* rfModule;
    bool capturing;
    uint32_t captureStartTime;

    // Static members for ISR
    static SignalCapture* instance;
    static volatile uint32_t timings[MAX_SIGNAL_TIMINGS];
    static volatile uint16_t timingIndex;
    static volatile uint32_t lastTransitionTime;
    static volatile bool captureActive;

    static void IRAM_ATTR handleInterrupt();
};

#endif // SIGNAL_CAPTURE_H
