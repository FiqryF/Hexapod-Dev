#include "communication/dashboard.h"

#include <LittleFS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_flash.h>
#include <esp32s3/spiram.h>

#include "audio/bench_audio.h"
#include "config/diagnostics.h"
#include "config/hardware.h"
#include "diagnostics/hardware_tests.h"
#include "drivers/servo_bench.h"
#include "vision/bench_camera.h"

namespace dashboard {
namespace {

WebServer web(80);
char key[33]{};
bool fsReady = false;
uint32_t flash = 0, voiceResult = 0, diagnosticRun = 0;
bool heardHi = false, replied = false;

void result(bool ok, const char* description, int errorCode = 409) {
    web.send(ok ? 200 : errorCode, "text/plain; charset=utf-8", description);
}

bool authorize() {
    const String supplied = web.header("X-Hexapod-Key");
    unsigned difference = supplied.length() != 32;
    for (size_t i = 0; i < 32; ++i) difference |= supplied[i] ^ key[i];
    if (!difference) return true;
    result(false, "Enter the control key from the UART monitor", 403);
    return false;
}

bool number(const char* name, int min, int max, int& value) {
    const String raw = web.arg(name);
    if (raw.isEmpty() || raw.length() > 10) return false;
    const auto first = raw.c_str();
    for (const char* digit = first + (first[0] == '-'); *digit; ++digit) {
        if (*digit < '0' || *digit > '9') return false;
    }
    char* end;
    const auto parsed = strtoll(first, &end, 10);
    if (end == first || *end || parsed < min || parsed > max) return false;
    value = parsed;
    return true;
}

void appendStatus(String& json, const char* name, bench::Status status) {
    json += '"'; json += name; json += "\":\""; json += bench::label(status); json += "\",";
}

void telemetry() {
    const auto cam = camera::reading();
    const auto mic = audio::reading();
    const uint32_t psram = psramFound() ? esp_spiram_get_size() : 0;
    const auto& bus = bench::bus;
    const bool sensorPaused = servo::armed();
    String json;
    json.reserve(3100);
    json += "{\"status\":{";
    appendStatus(json, "esp", flash == diagnostics::expectedFlashBytes &&
        psram == diagnostics::expectedPsramBytes ? bench::Status::Pass : bench::Status::Warning);
    appendStatus(json, "pins", hardware::validPins(hardware::servoWiringConfirmed) ?
        bench::Status::Pass : bench::Status::Fail);
    appendStatus(json, "i2c", bus.bus);
    appendStatus(json, "pcaA", bus.pcaA);
    appendStatus(json, "pcaB", bus.pcaB);
    appendStatus(json, "imu", sensorPaused ? bench::Status::Warning : bus.imu);
    appendStatus(json, "tof", sensorPaused ? bench::Status::Warning : bus.tof);
    appendStatus(json, "camera", cam.status);
    appendStatus(json, "mic", mic.status);
    appendStatus(json, "speaker", audio::speakerStatus());
    appendStatus(json, "power", bench::Status::Untested);
    json.remove(json.length() - 1);

    char system[300];
    snprintf(system, sizeof(system),
        "},\"chip\":\"%s\",\"revision\":%u,\"flash\":%u,\"psram\":%u,\"heap\":%u,"
        "\"psramFree\":%u,\"uptime\":%u,\"ip\":\"%s\",\"rssi\":%d,\"diagnosticRun\":%u,\"addresses\":[",
        ESP.getChipModel(), unsigned(ESP.getChipRevision()), unsigned(flash), unsigned(psram),
        unsigned(ESP.getFreeHeap()), unsigned(ESP.getFreePsram()), unsigned(millis() / 1000),
        WiFi.localIP().toString().c_str(), WiFi.RSSI(), unsigned(diagnosticRun));
    json += system;
    bool anyAddress = false;
    for (unsigned address = 8; address < 120; ++address) {
        if (!bus.seen[address]) continue;
        if (anyAddress) json += ',';
        json += address;
        anyAddress = true;
    }
    char sensors[500];
    snprintf(sensors, sizeof(sensors),
        "],\"imu\":{\"valid\":%u,\"paused\":%u,\"calibrating\":%u,\"accel\":[%.3f,%.3f,%.3f],"
        "\"gyro\":[%.2f,%.2f,%.2f],\"roll\":%.1f,\"pitch\":%.1f,\"calibration\":\"%s\"},"
        "\"tof\":{\"model\":\"%s\",\"valid\":%u,\"mm\":%d},"
        "\"camera\":{\"enabled\":%u,\"streaming\":%u,\"width\":%u,\"height\":%u,"
        "\"pid\":%u,\"fps\":%.1f,\"error\":%u}",
        bus.imuValid && !sensorPaused, sensorPaused, bus.calibrating, bus.accel[0], bus.accel[1], bus.accel[2],
        bus.gyro[0], bus.gyro[1], bus.gyro[2], bus.roll, bus.pitch, bus.calibration, bus.tofModel,
        bus.distanceValid && !sensorPaused, bus.distanceMm, cam.enabled, cam.streaming, cam.width, cam.height,
        cam.pid, cam.fps, cam.error);
    json += sensors;
    char audioState[250];
    snprintf(audioState, sizeof(audioState),
        ",\"speakerBusy\":%u,\"voice\":{\"id\":%u,\"hi\":%u,\"reply\":%u},"
        "\"mic\":{\"level\":%u,\"floor\":%u,\"rate\":%u,\"recording\":%u,"
        "\"busy\":%u,\"calibrating\":%u,\"voiceJob\":%u,\"wave\":[",
        audio::speakerBusy(), unsigned(voiceResult), heardHi, replied, mic.level, mic.floor,
        unsigned(mic.rate), unsigned(mic.recording), mic.recordingNow, mic.calibrating,
        unsigned(mic.voiceJob));
    json += audioState;
    for (unsigned i = 0; i < 64; ++i) {
        if (i) json += ',';
        json += mic.wave[i];
    }
    json += "]},\"servo\":{\"available\":"; json += servo::available();
    json += ",\"armed\":"; json += servo::armed();
    json += ",\"message\":\""; json += servo::state();
    json += "\",\"calibration\":[";
    for (unsigned i = 0; i < 3; ++i) {
        if (i) json += ',';
        const auto c = servo::calibration(i);
        char row[60];
        snprintf(row, sizeof(row), "[%d,%d,%d,%d,%d,%d,%d]",
            c.low, c.neutral, c.high, c.lowUs, c.neutralUs, c.highUs, c.direction);
        json += row;
    }
    json += "]}}";
    web.sendHeader("Cache-Control", "no-store");
    web.send(200, "application/json", json);
}

void recording() {
    if (!authorize()) return;
    int id;
    const size_t size = number("id", 1, INT32_MAX, id) ? audio::recordingSize(id) : 0;
    if (!size) return result(false, "Recording unavailable", 404);
    web.sendHeader("Cache-Control", "no-store");
    web.setContentLength(size);
    web.send(200, "audio/wav", "");
    auto client = web.client();
    audio::sendRecording(client);
}

void action() {
    if (!authorize()) return;
    const String command = web.arg("command");
    if (command == "stop" || command == "disable") {
        servo::stop();
        return result(true, "Servo outputs disabled");
    }
    if (command == "lease") return result(servo::renew(), "Servo lease");
    if (command == "arm") {
        const bool ok = web.arg("confirmed") == "1" && !audio::speakerBusy() &&
            !audio::reading().recordingNow && servo::arm();
        return result(ok, ok ? "Servo armed. Choose a motion command." :
            "Arm requires verified OE, both PCA boards, three calibrations and bench confirmation");
    }
    if (command == "move" || command == "test") {
        int joint, angle;
        const bool ok = command == "test" ?
            number("joint", -1, 2, joint) && servo::test(joint) :
            number("joint", 0, 2, joint) && number("angle", 0, 180, angle) && servo::move(joint, angle);
        return result(ok, ok ? "Motion accepted" : "Motion requires an active arm and valid calibration");
    }
    if (command == "servo-calibrate") {
        int joint;
        servo::Calibration c{};
        const bool ok = number("joint", 0, 2, joint) &&
            number("low", 0, 180, c.low) && number("neutral", 0, 180, c.neutral) &&
            number("high", 0, 180, c.high) &&
            number("lowUs", hardware::minPulseUs, hardware::maxPulseUs, c.lowUs) &&
            number("neutralUs", hardware::minPulseUs, hardware::maxPulseUs, c.neutralUs) &&
            number("highUs", hardware::minPulseUs, hardware::maxPulseUs, c.highUs) &&
            number("direction", -1, 1, c.direction) && servo::calibrate(joint, c);
        return result(ok, ok ? "Calibration saved for this boot" :
            "Disable servo and set ordered levels, with angle limits within 15 degrees of neutral");
    }
    if (command == "camera-stop") {
        camera::stop();
        return result(true, "Camera stream stopped");
    }
    if (servo::armed()) return result(false, "Disable servo outputs before other diagnostics");
    if (command == "safe" || command == "scan") {
        bench::scanBus();
        if (command == "safe") {
            audio::startMic();
            camera::probe();
            diagnosticRun = millis() / 1000 + 1;
        }
        return result(true, command == "safe" ?
            "System and confirmed I2C, microphone and camera checks requested" : "I2C scan requested");
    }
    if (command == "imu-calibrate") {
        const bool ok = bench::calibrateImu();
        return result(ok, ok ? "Keep the MPU6050 stationary and level with +Z up" : "MPU6050 data unavailable");
    }
    if (command == "mic-calibrate" || command == "record" || command == "listen") {
        audio::startMic();
        const bool ok = command == "mic-calibrate" ? audio::calibrate() : audio::record(command == "listen");
        return result(ok, ok ? "Microphone action started" : "Microphone unavailable or busy");
    }
    if (command == "tone" || command == "halo") {
        int volume;
        const bool ok = number("volume", 1, hardware::speakerMaxVolume, volume) &&
            audio::play(command == "halo", volume);
        return result(ok, ok ? "Playback started on hexapod" : "Playback unavailable or volume out of range");
    }
    if (command == "voice-result") {
        int id;
        const auto mic = audio::reading();
        if (!number("id", 1, INT32_MAX, id) || static_cast<uint32_t>(id) != mic.voiceJob ||
            voiceResult == mic.voiceJob) return result(false, "Voice result is stale");
        voiceResult = id;
        heardHi = web.arg("hi") == "1";
        replied = heardHi && audio::play(true, 20);
        return result(true, "Voice result recorded");
    }
    if (command == "camera-start") {
        const String resolution = web.arg("resolution");
        const bool ok = (resolution == "qvga" || resolution == "vga") && camera::start(resolution == "vga");
        return result(ok, ok ? "Camera started" : "Check camera pinout, supply, PSRAM and stream state");
    }
    result(false, "Unknown command", 404);
}

void serve(const char* path, const char* mime) {
    File file = fsReady ? LittleFS.open(path, "r") : File{};
    if (!file) {
        result(false, "Dashboard assets unavailable. Build and upload LittleFS after approval.", 503);
        return;
    }
    web.streamFile(file, mime);
}

}  // namespace

void begin(bool filesystemReady) {
    fsReady = filesystemReady;
    esp_flash_get_physical_size(nullptr, &flash);
    uint8_t secret[16];
    esp_fill_random(secret, sizeof(secret));
    for (size_t i = 0; i < sizeof(secret); ++i) snprintf(key + i * 2, 3, "%02x", secret[i]);
    Serial.printf("Dashboard control key: %s\n", key);
    const char* headers[] = {"X-Hexapod-Key"};
    web.collectHeaders(headers, 1);
    web.on("/", HTTP_GET, [] { serve("/index.html", "text/html; charset=utf-8"); });
    web.on("/style.css", HTTP_GET, [] { serve("/style.css", "text/css"); });
    web.on("/app.js", HTTP_GET, [] { serve("/app.js", "text/javascript"); });
    web.on("/api/status", HTTP_GET, telemetry);
    web.on("/api/recording", HTTP_GET, recording);
    web.on("/api/action", HTTP_POST, action);
    web.onNotFound([] { result(false, "Path not found", 404); });
    web.begin();
}

void update() { web.handleClient(); }

}  // namespace dashboard
