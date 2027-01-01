#include "diagnostics/serial_monitor.h"

#include <Arduino.h>
#include <esp_flash.h>
#include <esp32s3/spiram.h>

#include "audio/bench_audio.h"
#include "config/diagnostics.h"
#include "config/hardware.h"
#include "diagnostics/command_line.h"
#include "diagnostics/hardware_tests.h"
#include "drivers/servo_bench.h"
#include "vision/bench_camera.h"

namespace serialMonitor {
namespace {

using bench::Status;
CommandLine input;
bool micAttempted = false, trackSpeaker = false, watch = false;
const char* pendingJoint = nullptr;
uint32_t lastWatch = 0;

void report(Status status, const char* component, const char* detail) {
    Serial.printf("[%s] %s | %s\n", bench::label(status), component, detail);
}

void help() {
    Serial.println("help | status | scan | watch | camera | mic | mic floor | speaker");
    Serial.println("servo coxa confirm | servo femur confirm | servo tibia confirm");
    Serial.println("servo leg confirm | stop");
    Serial.println("Only confirm a servo test after verifying supply, OE and safe mechanical position.");
}

void sensors() {
    const auto& bus = bench::bus;
    if (bus.imuValid) {
        Serial.printf("[%s] MPU6050 | accel %.3f %.3f %.3f g | gyro %.2f %.2f %.2f deg/s | "
                      "roll %.1f pitch %.1f deg\n", bench::label(bus.imu),
                      bus.accel[0], bus.accel[1], bus.accel[2], bus.gyro[0], bus.gyro[1],
                      bus.gyro[2], bus.roll, bus.pitch);
    } else {
        report(bus.imu, "MPU6050", "No valid sample");
    }
    if (bus.distanceValid) {
        Serial.printf("[%s] ToF | %s | %d mm (%.1f cm)\n", bench::label(bus.tof),
                      bus.tofModel, bus.distanceMm, bus.distanceMm / 10.0);
    } else {
        report(bus.tof, "ToF", bus.tof == Status::Untested ? "Use scan to identify sensor" : bus.tofModel);
    }
    const auto mic = audio::reading();
    if (micAttempted) {
        const auto state = mic.status == Status::Pass && !mic.rate ? Status::Warning : mic.status;
        Serial.printf("[%s] Microphone ADC | %u Hz | level %u | floor %u%s\n",
                      bench::label(state), unsigned(mic.rate), unsigned(mic.level),
                      unsigned(mic.floor), mic.calibrating ? " | calibrating" : "");
    } else {
        report(Status::Untested, "Microphone ADC", "Use mic to start sampling after supply check");
    }
}

void cameraStatus() {
    const auto reading = camera::reading();
    if (reading.jpegBytes) {
        Serial.printf("[%s] Camera | sensor PID 0x%04X | JPEG %ux%u | %u bytes\n",
                      bench::label(reading.status), reading.pid, reading.width, reading.height,
                      unsigned(reading.jpegBytes));
    } else if (reading.error) {
        Serial.printf("[FAIL] Camera | sensor PID 0x%04X | error 0x%08X\n", reading.pid, reading.error);
    } else {
        report(Status::Untested, "Camera", "Check pinout and supply, then use camera");
    }
}

void speakerStatus() {
    const auto state = audio::speakerStatus();
    if (state == Status::Pass) report(Status::Warning, "Speaker", "I2S sent; confirm sound at speaker");
    else report(state, "Speaker", audio::speakerBusy() ? "Sending test tone" : "Use speaker after supply check");
}

void status() {
    uint32_t flash = 0;
    const auto flashOk = esp_flash_get_physical_size(nullptr, &flash) == ESP_OK;
    const unsigned psram = psramFound() ? esp_spiram_get_size() : 0;
    const auto system = flashOk && flash == diagnostics::expectedFlashBytes &&
        psram == diagnostics::expectedPsramBytes ? Status::Pass : Status::Warning;
    Serial.printf("[%s] %s | flash %u | PSRAM %u | free heap %u bytes | uptime %u s\n",
                  bench::label(system), ESP.getChipModel(), unsigned(flash), psram,
                  unsigned(ESP.getFreeHeap()), unsigned(millis() / 1000));
    report(hardware::validPins(hardware::servoWiringConfirmed) ? Status::Pass : Status::Fail,
           "GPIO map", "Software conflict check; verify actual PCB");
    report(bench::bus.bus, "I2C", "Use scan to list addresses");
    report(bench::bus.pcaA, "PCA9685 A 0x40", "I2C address check");
    report(bench::bus.pcaB, "PCA9685 B 0x41", "I2C address check");
    sensors();
    cameraStatus();
    speakerStatus();
    report(Status::Untested, "Power", "Measure regulators, battery, fuse and servo rail manually");
    report(Status::Untested, "Servo feedback", servo::state());
}

void testServo(int joint, const char* name) {
    if (!servo::available()) {
        report(Status::Untested, "Servo", "Verify supply, OE, I2C and both PCA9685 boards");
        return;
    }
    for (unsigned i = 0; i < 3; ++i) {
        if (!servo::valid(servo::calibration(i))) {
            report(Status::Untested, "Servo", "Set all three verified Front Left calibrations");
            return;
        }
    }
    if (!servo::arm() || !servo::test(joint)) {
        const char* reason = servo::state();
        servo::stop();
        report(Status::Fail, name, reason);
        return;
    }
    // The existing hardware watchdog expires the lease even if the serial adapter disconnects.
    // This short test deliberately never renews it.
    pendingJoint = name;
    report(Status::Warning, name, "Motion requested; observe the joint");
}

void run(const char* command) {
    if (strcmp(command, "stop") == 0) {
        servo::stop();
        pendingJoint = nullptr;
        report(Status::Warning, "Servo", "Stop requested; PWM disabled by OE on verified wiring");
        return;
    }
    if (servo::armed()) {
        report(Status::Warning, "Servo", "Wait for the test or type stop");
        return;
    }
    if (strcmp(command, "help") == 0) help();
    else if (strcmp(command, "status") == 0) status();
    else if (strcmp(command, "watch") == 0) {
        watch = !watch;
        Serial.println(watch ? "Live samples on (type watch to stop)" : "Live samples off");
    } else if (strcmp(command, "scan") == 0) {
        bench::scanBus();
        report(bench::bus.bus, "I2C", hardware::i2cConfirmed ? "Scan complete" : "Wiring or power unconfirmed");
        for (unsigned address = 8; address < 120; ++address) {
            if (bench::bus.seen[address]) Serial.printf("  ACK 0x%02X\n", address);
        }
        report(bench::bus.pcaA, "PCA9685 A 0x40", "I2C address check");
        report(bench::bus.pcaB, "PCA9685 B 0x41", "I2C address check");
    } else if (strcmp(command, "camera") == 0) {
        camera::probe();
        camera::update();
        cameraStatus();
    } else if (strcmp(command, "mic") == 0 || strcmp(command, "mic floor") == 0) {
        audio::startMic();
        micAttempted = true;
        if (strcmp(command, "mic floor") == 0) {
            const bool started = audio::calibrate();
            report(started ? Status::Warning : audio::reading().status, "Microphone floor",
                   started ? "Keep quiet for an ADC sample window" : "Calibration unavailable");
        } else {
            sensors();
        }
    } else if (strcmp(command, "speaker") == 0) {
        if (audio::play(false, 10)) trackSpeaker = true;
        speakerStatus();
    } else if (audio::speakerBusy()) {
        report(Status::Warning, "Speaker", "Wait for the tone before moving a servo");
    } else if (strcmp(command, "servo coxa confirm") == 0) testServo(0, "Front Left coxa");
    else if (strcmp(command, "servo femur confirm") == 0) testServo(1, "Front Left femur");
    else if (strcmp(command, "servo tibia confirm") == 0) testServo(2, "Front Left tibia");
    else if (strcmp(command, "servo leg confirm") == 0) testServo(-1, "Front Left leg");
    else Serial.println("Unknown command. Type help.");
}

}  // namespace

void begin() {
    Serial.println("Hexapod Serial Monitor at 115200 baud");
    help();
    status();
}

void update() {
    if (pendingJoint && !servo::armed()) {
        const char* state = servo::state();
        const bool complete = strcmp(state, "Test complete, OE disabled") == 0;
        report(complete ? Status::Warning : Status::Fail, pendingJoint, state);
        if (complete) Serial.println("Confirm actual movement visually. MG90S has no position feedback here.");
        pendingJoint = nullptr;
    }
    if (trackSpeaker && !audio::speakerBusy()) {
        speakerStatus();
        trackSpeaker = false;
    }
    if (watch && !servo::armed() && millis() - lastWatch >= 1000) {
        lastWatch = millis();
        sensors();
    }
    for (unsigned count = 0; count < 64 && Serial.available(); ++count) {
        const auto event = input.push(static_cast<char>(Serial.read()));
        if (event == CommandLine::Event::Ready) run(input.text());
        else if (event == CommandLine::Event::Rejected) Serial.println("Invalid line. Type help.");
    }
}

}  // namespace serialMonitor
