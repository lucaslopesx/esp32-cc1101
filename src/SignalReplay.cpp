#include "SignalReplay.h"

SignalReplay::SignalReplay()
    : rfModule(nullptr), replaying(false), currentRepetition(0) {
}

void SignalReplay::begin(RFModule* rf) {
    rfModule = rf;
}

bool SignalReplay::replay(const Signal& signal, uint8_t repetitions) {
    if (!rfModule || !rfModule->isReady()) {
        Serial.println("[Replay] RF module not ready");
        return false;
    }

    if (replaying) {
        Serial.println("[Replay] Already replaying");
        return false;
    }

    if (signal.count < 2) {
        Serial.println("[Replay] Invalid signal (too few pulses)");
        return false;
    }

    replaying = true;
    currentRepetition = 0;

    Serial.print("[Replay] Starting ");
    Serial.print(repetitions);
    Serial.print(" repetitions, ");
    Serial.print(signal.count);
    Serial.println(" pulses");

    // Start direct transmit mode
    if (!rfModule->startDirectTransmit()) {
        Serial.println("[Replay] Failed to start direct transmit");
        replaying = false;
        return false;
    }

    int gdo0Pin = rfModule->getGDO0Pin();
    portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

    // Transmit the signal multiple times
    for (uint8_t rep = 0; rep < repetitions; rep++) {
        currentRepetition = rep + 1;

        // Transmit each pulse with precise timing
        for (uint16_t i = 0; i < signal.count; i++) {
            // Alternate between HIGH and LOW
            // Start with HIGH (first pulse is typically the carrier on)
            bool level = (i % 2 == 0);

            // Critical section for precise timing
            portENTER_CRITICAL(&mux);
            digitalWrite(gdo0Pin, level ? HIGH : LOW);
            delayMicroseconds(signal.timings[i]);
            portEXIT_CRITICAL(&mux);
        }

        // Ensure LOW state between repetitions
        digitalWrite(gdo0Pin, LOW);

        // Gap between repetitions
        if (rep < repetitions - 1) {
            delay(REPLAY_GAP_MS);
        }
    }

    // Ensure we end LOW
    digitalWrite(gdo0Pin, LOW);

    // Return to standby
    rfModule->standby();

    replaying = false;
    currentRepetition = 0;

    Serial.println("[Replay] Complete");
    return true;
}
