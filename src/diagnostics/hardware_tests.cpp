#include "diagnostics/hardware_tests.h"

#include <Wire.h>
#include <VL53L0X.h>
#include <VL53L1X.h>

#include "config/hardware.h"

namespace bench {

BusReadings bus;
namespace {
constexpr uint8_t tofAddress = 0x29;
constexpr uint8_t imuSample = 0x3B;
constexpr unsigned biasSamples = 100;
uint8_t imuAddress = 0;
unsigned calibrationSamples = 0;
float gyroBias[3]{}, gyroSum[3]{}, accelBias[3]{}, accelSum[3]{};
uint32_t nextSample = 0;
bool busStarted = false;
VL53L0X l0;
VL53L1X l1;
enum class Model { Unknown, L0, L1 };
Model model = Model::Unknown;
bool tofReady = false;

bool writeRegister(uint8_t address, uint8_t reg, uint8_t value) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool readBytes(uint8_t address, uint16_t reg, bool wide, uint8_t* output, size_t count) {
    Wire.beginTransmission(address);
    if (wide) Wire.write(reg >> 8);
    Wire.write(reg & 0xFF);
    if (Wire.endTransmission(false) || Wire.requestFrom(address, count) != count) return false;
    for (size_t i = 0; i < count; ++i) output[i] = Wire.read();
    return true;
}

void identifyImu() {
    for (uint8_t address : {0x68, 0x69}) {
        uint8_t id = 0;
        if (bus.seen[address] && readBytes(address, 0x75, false, &id, 1) &&
            id == 0x68 && writeRegister(address, 0x6B, 0x01) &&
            writeRegister(address, 0x1B, 0x00) && writeRegister(address, 0x1C, 0x00)) {
            imuAddress = address;
            bus.imu = Status::Warning;
            return;
        }
    }
    bus.imu = Status::Fail;
}

void identifyTof() {
    uint8_t id[2]{};
    if (readBytes(tofAddress, 0xC0, false, id, 1) && id[0] == 0xEE) {
        model = Model::L0;
        bus.tofModel = "VL53L0X";
        l0.setTimeout(25);
        tofReady = l0.init();
        if (tofReady) l0.startContinuous(60);
    } else if (readBytes(tofAddress, 0x010F, true, id, 2) && id[0] == 0xEA && id[1] == 0xCC) {
        model = Model::L1;
        bus.tofModel = "VL53L1X";
        l1.setTimeout(25);
        tofReady = l1.init();
        if (tofReady) l1.startContinuous(60);
    }
    bus.tof = tofReady ? Status::Warning : Status::Fail;
}

bool pwm(uint8_t address, uint8_t channel, unsigned ticks) {
    Wire.beginTransmission(address);
    Wire.write(0x06 + 4 * channel);
    Wire.write(0);
    Wire.write(0);
    Wire.write(ticks & 0xFF);
    Wire.write(ticks ? ticks >> 8 : 0x10);  // FULL_OFF when no pulse is requested.
    return Wire.endTransmission() == 0;
}

bool configurePca(uint8_t address) {
    constexpr auto prescale = (hardware::pcaClockHz + 2048 * hardware::servoHz) /
                              (4096 * hardware::servoHz) - 1;
    static_assert(prescale >= 3 && prescale <= 255, "Invalid PCA9685 prescale");
    if (!writeRegister(address, 0x00, 0x30) ||  // SLEEP and auto-increment, no ALLCALL.
        !writeRegister(address, 0x01, 0x04) ||  // Totem pole, outputs low at OE high.
        !writeRegister(address, 0xFE, prescale)) return false;
    for (uint8_t channel = 0; channel < 16; ++channel) {
        if (!pwm(address, channel, 0)) return false;
    }
    return writeRegister(address, 0x00, 0x20);
}

}  // namespace

const char* label(Status status) {
    switch (status) {
        case Status::Pass: return "PASS";
        case Status::Warning: return "WARNING";
        case Status::Fail: return "FAIL";
        default: return "NOT TESTED";
    }
}

void scanBus() {
    if (!hardware::i2cConfirmed || !hardware::validPins(hardware::servoWiringConfirmed)) return;
    if (!busStarted) {
        if (!Wire.begin(hardware::sda, hardware::scl, 100000)) {
            bus.bus = Status::Fail;
            return;
        }
        Wire.setTimeOut(15);
        busStarted = true;
    }
    for (uint8_t address = 8; address < 120; ++address) {
        Wire.beginTransmission(address);
        bus.seen[address] = Wire.endTransmission() == 0;
    }
    bus.pcaA = bus.seen[hardware::frontLeft.address] ? Status::Pass : Status::Fail;
    bus.pcaB = bus.seen[hardware::otherPca] ? Status::Pass : Status::Fail;
    bool found = false;
    for (bool seen : bus.seen) found |= seen;
    bus.bus = found ? Status::Pass : Status::Warning;
    if (!imuAddress) identifyImu();
    if (!tofReady && bus.seen[tofAddress]) identifyTof();
    if (!bus.seen[tofAddress]) {
        tofReady = false;
        bus.distanceValid = false;
        bus.tof = Status::Fail;
    }
}

bool calibrateImu() {
    if (!bus.imuValid) return false;
    calibrationSamples = biasSamples;
    memset(gyroSum, 0, sizeof(gyroSum));
    memset(accelSum, 0, sizeof(accelSum));
    bus.calibrating = true;
    bus.calibration = "Measuring stationary +Z";
    return true;
}

void updateSensors() {
    if (static_cast<int32_t>(millis() - nextSample) < 0) return;
    nextSample = millis() + 50;
    if (imuAddress) {
        uint8_t data[14];
        bus.imuValid = readBytes(imuAddress, imuSample, false, data, sizeof(data));
        bus.imu = bus.imuValid ? Status::Pass : Status::Fail;
        if (bus.imuValid) {
            float rawGyro[3], rawAccel[3];
            for (unsigned axis = 0; axis < 3; ++axis) {
                const unsigned a = axis * 2, g = a + 8;
                rawAccel[axis] = static_cast<int16_t>(data[a] << 8 | data[a + 1]) / 16384.0f;
                bus.accel[axis] = rawAccel[axis] - accelBias[axis];
                rawGyro[axis] = static_cast<int16_t>(data[g] << 8 | data[g + 1]) / 131.0f;
                bus.gyro[axis] = rawGyro[axis] - gyroBias[axis];
            }
            if (calibrationSamples && (fabsf(rawAccel[0]) > .25f || fabsf(rawAccel[1]) > .25f ||
                fabsf(rawAccel[2] - 1) > .25f || fabsf(rawGyro[0]) > 12 ||
                fabsf(rawGyro[1]) > 12 || fabsf(rawGyro[2]) > 12)) {
                calibrationSamples = 0;
                bus.calibrating = false;
                bus.calibration = "Keep sensor stationary and level with +Z up";
            }
            if (calibrationSamples) {
                for (unsigned axis = 0; axis < 3; ++axis) {
                    gyroSum[axis] += rawGyro[axis];
                    accelSum[axis] += rawAccel[axis];
                    if (calibrationSamples == 1) {
                        gyroBias[axis] = gyroSum[axis] / biasSamples;
                        accelBias[axis] = accelSum[axis] / biasSamples - (axis == 2);
                    }
                }
                if (!--calibrationSamples) {
                    bus.calibrating = false;
                    bus.calibration = "Offset calibration applied";
                }
            }
            const float x = bus.accel[0], y = bus.accel[1], z = bus.accel[2];
            bus.roll = degrees(atan2f(y, z));
            bus.pitch = degrees(atan2f(-x, hypotf(y, z)));
        } else {
            if (calibrationSamples) bus.calibration = "Calibration interrupted by I2C error";
            calibrationSamples = 0;
            bus.calibrating = false;
        }
    }
    if (!tofReady) return;
    bool hasSample = false;
    if (model == Model::L1) {
        if (l1.dataReady()) {
            hasSample = true;
            bus.distanceMm = l1.read(false);
            bus.distanceValid = l1.last_status == 0 &&
                l1.ranging_data.range_status == VL53L1X::RangeValid;
        }
    } else {
        uint8_t ready = 0;
        hasSample = readBytes(tofAddress, 0x13, false, &ready, 1) && (ready & 7);
        if (hasSample) {
            uint8_t sample[12]{};
            bus.distanceValid = readBytes(tofAddress, 0x14, false, sample, sizeof(sample)) &&
                writeRegister(tofAddress, 0x0B, 1) && ((sample[0] >> 3) & 0x0F) == 11;
            bus.distanceMm = sample[10] << 8 | sample[11];
        }
    }
    static uint32_t lastRange = 0;
    if (hasSample && bus.distanceValid) lastRange = millis();
    if (millis() - lastRange > 250) bus.distanceValid = false;
    bus.tof = bus.distanceValid ? Status::Pass : Status::Warning;
}

bool pcaReady() {
    return bus.pcaA == Status::Pass && bus.pcaB == Status::Pass;
}

bool preparePwm() {
    if (!pcaReady()) return false;
    if (!configurePca(hardware::frontLeft.address)) {
        bus.pcaA = Status::Fail;
        return false;
    }
    if (!configurePca(hardware::otherPca)) {
        bus.pcaB = Status::Fail;
        return false;
    }
    return true;
}

bool writePulse(unsigned joint, int microseconds) {
    if (joint >= 3 || (microseconds != 0 &&
        (microseconds < hardware::minPulseUs || microseconds > hardware::maxPulseUs))) return false;
    constexpr unsigned divider = (hardware::pcaClockHz + 2048 * hardware::servoHz) /
                                 (4096 * hardware::servoHz);
    const auto ticks = (uint64_t(microseconds) * hardware::pcaClockHz + divider * 500000) /
                       (divider * 1000000);
    return pwm(hardware::frontLeft.address, hardware::frontLeft.channels[joint], ticks);
}

}  // namespace bench
