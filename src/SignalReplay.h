#ifndef SIGNAL_REPLAY_H
#define SIGNAL_REPLAY_H

#include <Arduino.h>
#include "config.h"
#include "RFModule.h"
#include "SignalCapture.h"

class SignalReplay {
public:
    SignalReplay();

    void begin(RFModule* rf);

    // Replay control
    bool replay(const Signal& signal, uint8_t repetitions = REPLAY_REPETITIONS);
    bool isReplaying() const { return replaying; }

    // Status
    uint8_t getCurrentRepetition() const { return currentRepetition; }

private:
    RFModule* rfModule;
    volatile bool replaying;
    volatile uint8_t currentRepetition;

    void transmitSignal(const Signal& signal);
};

#endif // SIGNAL_REPLAY_H
