#include "drivers/servo_bench.h"

#include <driver/gpio.h>
#include <esp_timer.h>

#include "config/hardware.h"
#include "diagnostics/hardware_tests.h"

namespace servo {
namespace {

Calibration values[3]{
    hardware::frontLeft.calibration[0],
    hardware::frontLeft.calibration[1],
    hardware::frontLeft.calibration[2],
};
int current[3]{}, targets[3]{};
uint8_t moving = 0;
bool testing = false;
bool returnToNeutral = false;
unsigned nextStep = 0;
bool ready = false, isArmed = false, timedOut = false;
int64_t leaseUntil = 0, commandUntil = 0;
portMUX_TYPE gate = portMUX_INITIALIZER_UNLOCKED;
esp_timer_handle_t watchdog = nullptr;
const char* message = "Physical OE and supply confirmation pending";

void oe(bool disabled) {
    gpio_set_level(static_cast<gpio_num_t>(hardware::servoOe), disabled);
}

void watchdogTick(void*) {
    const auto now = esp_timer_get_time();
    portENTER_CRITICAL(&gate);
    if (isArmed && (now >= leaseUntil || now >= commandUntil)) {
        oe(true);
        isArmed = false;
        timedOut = true;
    }
    portEXIT_CRITICAL(&gate);
}

bool setTargets(uint8_t mask, bool sequence) {
    const auto now = esp_timer_get_time();
    portENTER_CRITICAL(&gate);
    const bool live = isArmed && now < leaseUntil && now < commandUntil;
    if (live) commandUntil = now + hardware::servoCommandMs * 1000LL;
    portEXIT_CRITICAL(&gate);
    if (!live) return false;
    moving = mask;
    testing = sequence;
    returnToNeutral = false;
    message = sequence ? "Test in progress" : "Moving";
    return true;
}

}  // namespace

void begin() {
    if (!hardware::servoWiringConfirmed || !hardware::i2cConfirmed ||
        !hardware::validPins(true) || !GPIO_IS_VALID_OUTPUT_GPIO(hardware::servoOe)) return;
    const auto pin = static_cast<gpio_num_t>(hardware::servoOe);
    if (gpio_set_level(pin, 1) != ESP_OK || gpio_set_direction(pin, GPIO_MODE_OUTPUT_OD) != ESP_OK) {
        message = "OE GPIO configuration failed";
        return;
    }
    esp_timer_create_args_t options{};
    options.callback = watchdogTick;
    options.name = "servo_oe";
    ready = esp_timer_create(&options, &watchdog) == ESP_OK &&
        esp_timer_start_periodic(watchdog, 20000) == ESP_OK;
    message = ready ? "Disabled" : "OE watchdog unavailable";
}

bool available() { return ready && bench::pcaReady(); }

bool armed() {
    portENTER_CRITICAL(&gate);
    const bool active = isArmed;
    portEXIT_CRITICAL(&gate);
    return active;
}

bool calibrate(unsigned joint, const Calibration& value) {
    if (joint >= 3 || armed() || !valid(value)) return false;
    values[joint] = value;
    return true;
}

Calibration calibration(unsigned joint) { return values[joint]; }

bool arm() {
    if (!available() || armed()) return false;
    for (const auto& value : values) if (!valid(value)) return false;
    stop();
    if (!bench::preparePwm()) {
        message = "PCA9685 initialization failed";
        return false;
    }
    for (unsigned joint = 0; joint < 3; ++joint) current[joint] = values[joint].neutral;
    const auto now = esp_timer_get_time();
    portENTER_CRITICAL(&gate);
    timedOut = false;
    isArmed = true;
    leaseUntil = now + hardware::servoLeaseMs * 1000LL;
    commandUntil = now + hardware::servoCommandMs * 1000LL;
    // OE stays high until the first explicit movement command writes valid PWM.
    portEXIT_CRITICAL(&gate);
    message = "Armed, waiting for motion";
    return true;
}

bool renew() {
    const auto now = esp_timer_get_time();
    portENTER_CRITICAL(&gate);
    const bool live = isArmed && now < leaseUntil && now < commandUntil;
    if (live) leaseUntil = now + hardware::servoLeaseMs * 1000LL;
    portEXIT_CRITICAL(&gate);
    return live;
}

bool move(unsigned joint, int angle) {
    if (joint >= 3 || !pulseFor(values[joint], angle) || !setTargets(1 << joint, false)) return false;
    targets[joint] = angle;
    return true;
}

bool test(int joint) {
    if (joint < -1 || joint >= 3) return false;
    for (unsigned i = 0; i < 3; ++i) if (!valid(values[i])) return false;
    if (!setTargets(joint == -1 ? 7 : 1 << joint, true)) return false;
    for (unsigned i = 0; i < 3; ++i) targets[i] = min(values[i].high, values[i].neutral + 3);
    return true;
}

void stop() {
    if (!ready) return;
    portENTER_CRITICAL(&gate);
    oe(true);
    isArmed = false;
    timedOut = false;
    portEXIT_CRITICAL(&gate);
    moving = 0;
    message = "Disabled";
}

void update() {
    if (!armed()) {
        portENTER_CRITICAL(&gate);
        const bool expired = timedOut;
        portEXIT_CRITICAL(&gate);
        if (expired) {
            moving = 0;
            message = "Timed out, OE disabled";
        }
        return;
    }
    if (!moving || static_cast<int32_t>(millis() - nextStep) < 0) return;
    nextStep = millis() + 50;
    bool arrived = true;
    for (unsigned i = 0; i < 3; ++i) {
        int pulse = 0;
        if (moving & (1 << i)) {
            current[i] += (targets[i] > current[i]) - (targets[i] < current[i]);
            arrived &= current[i] == targets[i];
            pulse = pulseFor(values[i], current[i]);
        }
        if (!bench::writePulse(i, pulse)) {
            stop();
            message = "I2C fault, OE disabled";
            return;
        }
    }
    const auto now = esp_timer_get_time();
    portENTER_CRITICAL(&gate);
    if (isArmed && now < leaseUntil && now < commandUntil) oe(false);
    portEXIT_CRITICAL(&gate);
    if (!arrived) return;
    if (testing && !returnToNeutral) {
        returnToNeutral = true;
        for (unsigned i = 0; i < 3; ++i) targets[i] = values[i].neutral;
    } else if (testing) {
        stop();
        message = "Test complete, OE disabled";
    } else {
        moving = 0;
        message = "Holding until stop or timeout";
    }
}

const char* state() { return message; }

}  // namespace servo
