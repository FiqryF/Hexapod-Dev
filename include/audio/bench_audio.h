#pragma once

#include <Arduino.h>

#include "diagnostics/hardware_tests.h"

namespace audio {

struct Reading {
    bench::Status status;
    uint16_t level, floor;
    int16_t wave[64];
    uint32_t recording, voiceJob, rate;
    bool recordingNow, calibrating;
};

void startMic();
Reading reading();
bool record(bool listenForHi);
bool calibrate();
size_t recordingSize(uint32_t id);
void sendRecording(Client& client);
bool play(bool greeting, unsigned volume);
bool speakerBusy();
bench::Status speakerStatus();
void update();

}  // namespace audio
