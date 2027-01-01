#pragma once

#include <stdint.h>

namespace hardware {

// Enable each group only after tracing the actual board and verifying its supply.
constexpr bool i2cConfirmed = false;
constexpr bool microphoneConfirmed = false;
constexpr bool speakerConfirmed = false;
constexpr bool cameraConfirmed = true;
constexpr bool servoWiringConfirmed = false;
constexpr int servoOe = -1;  // Shared active-low OE on both boards, external 3.3 V pull-up.

constexpr int sda = 41, scl = 42, mic = 1;
constexpr int bclk = 21, lrc = 14, dout = 47;
constexpr int xclk = 15, pclk = 13, vsync = 6, href = 7;
constexpr int siod = 4, sioc = 5, pwdn = -1, reset = -1;
constexpr int cameraData[] = {11, 9, 8, 10, 12, 18, 17, 16};

struct ServoCalibration {
    int low, neutral, high;
    int lowUs, neutralUs, highUs;
    int direction;
};

struct Leg {
    uint8_t address;
    uint8_t channels[3];
    ServoCalibration calibration[3];
};

// Unset calibrations are invalid. Entries follow Coxa, Femur and Tibia order.
constexpr Leg legs[] = {
    {0x40, {0, 1, 2}, {}}, {0x40, {3, 4, 5}, {}}, {0x40, {6, 7, 8}, {}},
    {0x41, {0, 1, 2}, {}}, {0x41, {3, 4, 5}, {}}, {0x41, {6, 7, 8}, {}},
};
constexpr Leg frontLeft = legs[0];
constexpr uint8_t otherPca = legs[3].address;
constexpr uint32_t pcaClockHz = 25000000;  // Replace with measured oscillator rate.
constexpr unsigned servoHz = 50;
constexpr unsigned servoLeaseMs = 1600;
constexpr unsigned servoCommandMs = 8000;
constexpr int maxTravel = 15;  // Degrees on either side of the verified neutral.
constexpr int minPulseUs = 1000, maxPulseUs = 2000;
constexpr unsigned speakerMaxVolume = 30;

constexpr bool peripheralPin(int pin) {
    return pin >= 1 && pin <= 48 && (pin < 22 || pin > 37) &&
        pin != 3 && pin != 19 && pin != 20 && (pin < 43 || pin > 46);
}

inline bool validPins(bool withServoOe) {
    const int pins[] = {
        sda, scl, mic, bclk, lrc, dout, xclk, pclk, vsync, href, siod, sioc,
        cameraData[0], cameraData[1], cameraData[2], cameraData[3],
        cameraData[4], cameraData[5], cameraData[6], cameraData[7],
        pwdn, reset, withServoOe ? servoOe : -1,
    };
    uint64_t used = 0;
    for (int pin : pins) {
        if (pin == -1) continue;
        if (!peripheralPin(pin)) return false;
        const uint64_t bit = 1ULL << pin;
        if (used & bit) return false;
        used |= bit;
    }
    return mic >= 1 && mic <= 10 && (!withServoOe || servoOe >= 0);
}

}  // namespace hardware
