#pragma once

#include <Arduino.h>

namespace bench {

enum class Status { Untested, Pass, Warning, Fail };
const char* label(Status status);

struct BusReadings {
    Status bus = Status::Untested, pcaA = Status::Untested, pcaB = Status::Untested;
    Status imu = Status::Untested, tof = Status::Untested;
    bool seen[128]{};
    float accel[3]{}, gyro[3]{}, roll = 0, pitch = 0;
    bool imuValid = false, distanceValid = false, calibrating = false;
    const char* calibration = "Idle";
    int distanceMm = 0;
    const char* tofModel = "Unverified";
};
extern BusReadings bus;

void scanBus();
void updateSensors();
bool calibrateImu();
bool pcaReady();
bool preparePwm();
bool writePulse(unsigned joint, int microseconds);

}  // namespace bench
