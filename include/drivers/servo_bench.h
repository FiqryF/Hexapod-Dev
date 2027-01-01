#pragma once

#include <stdint.h>
#include "config/hardware.h"

namespace servo {

using Calibration = hardware::ServoCalibration;

constexpr bool valid(const Calibration& c) {
    return c.low >= 0 && c.high <= 180 && c.low < c.neutral && c.neutral < c.high &&
        c.neutral - c.low <= hardware::maxTravel && c.high - c.neutral <= hardware::maxTravel &&
        c.lowUs >= hardware::minPulseUs && c.highUs <= hardware::maxPulseUs &&
        c.lowUs < c.neutralUs && c.neutralUs < c.highUs &&
        (c.direction == 1 || c.direction == -1);
}

constexpr int interpolate(int first, int last, int step, int steps) {
    return first + step * (last - first) / steps;
}

constexpr int pulseFor(const Calibration& c, int angle) {
    return !valid(c) || angle < c.low || angle > c.high ? 0 :
        angle < c.neutral
            ? interpolate(c.neutralUs, c.direction == 1 ? c.lowUs : c.highUs,
                          c.neutral - angle, c.neutral - c.low)
            : interpolate(c.neutralUs, c.direction == 1 ? c.highUs : c.lowUs,
                          angle - c.neutral, c.high - c.neutral);
}
void begin();
bool available();
bool armed();
bool calibrate(unsigned joint, const Calibration& value);
Calibration calibration(unsigned joint);
bool arm();
bool renew();
bool move(unsigned joint, int angle);
bool test(int joint);
void stop();
void update();
const char* state();

}  // namespace servo
