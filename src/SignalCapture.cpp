#include "SignalCapture.h"

// Static member initialization
SignalCapture* SignalCapture::instance = nullptr;
volatile uint32_t SignalCapture::timings[MAX_SIGNAL_TIMINGS];
volatile uint16_t SignalCapture::timingIndex = 0;
volatile uint32_t SignalCapture::lastTransitionTime = 0;
volatile bool SignalCapture::captureActive = false;

SignalCapture::SignalCapture()
    : rfModule(nullptr), capturing(false), captureStartTime(0) {
}

void SignalCapture::begin(RFModule* rf) {
    rfModule = rf;
    instance = this;

    // Clear timings array
    for (int i = 0; i < MAX_SIGNAL_TIMINGS; i++) {
        timings[i] = 0;
    }
}

void SignalCapture::loop() {
    // Check for signal completion
    if (capturing && isSignalComplete()) {
        // Signal complete, but we'll let the user call stopCapture()
        // This allows the web interface to poll for status
    }
}

bool SignalCapture::startCapture() {
    if (!rfModule || !rfModule->isReady()) {
        Serial.println("[Capture] RF module not ready");
        return false;
    }

    if (capturing) {
        Serial.println("[Capture] Already capturing");
        return false;
    }

    // Reset state
    timingIndex = 0;
    for (int i = 0; i < MAX_SIGNAL_TIMINGS; i++) {
        timings[i] = 0;
    }

    // Start direct receive mode
    if (!rfModule->startDirectReceive()) {
        Serial.println("[Capture] Failed to start direct receive");
        return false;
    }

    // Record start time
    captureStartTime = millis();
    lastTransitionTime = micros();

    // Enable capture
    captureActive = true;
    capturing = true;

    // Attach interrupt to GDO0 (CC1101 async direct RX data pin)
    attachInterrupt(digitalPinToInterrupt(rfModule->getGDO0Pin()),
                    handleInterrupt, CHANGE);

    Serial.println("[Capture] Started");
    return true;
}

Signal SignalCapture::stopCapture() {
    Signal signal;

    if (!capturing) {
        return signal;
    }

    // Disable capture first
    captureActive = false;
    capturing = false;

    // Detach interrupt
    detachInterrupt(digitalPinToInterrupt(rfModule->getGDO0Pin()));

    // Return to standby
    rfModule->standby();

    // Copy data to signal struct (with interrupts disabled briefly)
    noInterrupts();
    signal.count = timingIndex;
    for (int i = 0; i < timingIndex && i < MAX_SIGNAL_TIMINGS; i++) {
        signal.timings[i] = timings[i];
    }
    interrupts();

    signal.frequency = rfModule->getFrequency();
    signal.capturedAt = captureStartTime;

    Serial.print("[Capture] Stopped. Pulses: ");
    Serial.println(signal.count);

    return signal;
}

bool SignalCapture::isSignalComplete() const {
    if (!capturing) return false;

    // Check if we have enough pulses and timeout occurred
    uint32_t timeSinceLastPulse = micros() - lastTransitionTime;
    return (timingIndex > 10) && (timeSinceLastPulse > SIGNAL_TIMEOUT_US);
}

uint16_t SignalCapture::getCurrentPulseCount() const {
    return timingIndex;
}

uint32_t SignalCapture::getCaptureDuration() const {
    if (!capturing) return 0;
    return millis() - captureStartTime;
}

void IRAM_ATTR SignalCapture::handleInterrupt() {
    if (!captureActive) return;

    uint32_t now = micros();
    uint32_t duration = now - lastTransitionTime;

    // Filter noise and store valid pulses
    if (duration >= MIN_PULSE_US && duration <= MAX_PULSE_US) {
        if (timingIndex < MAX_SIGNAL_TIMINGS) {
            timings[timingIndex++] = duration;
        }
    }

    lastTransitionTime = now;
}
