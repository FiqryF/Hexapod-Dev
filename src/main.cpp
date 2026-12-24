#include <Arduino.h>
#include <esp_arduino_version.h>
#include <esp_flash.h>
#include <esp32-hal-psram.h>
#include <esp32s3/spiram.h>
#include <inttypes.h>

#include "config/diagnostics.h"

namespace {

void printDiagnostics() {
    uint32_t flashBytes = 0;
    const esp_err_t flashStatus = esp_flash_get_physical_size(nullptr, &flashBytes);
    const bool hasPsram = psramFound();
    const size_t psramBytes = hasPsram ? esp_spiram_get_size() : 0;

    Serial.println("\nHexapod Phase 1 diagnostics");
    Serial.printf("Chip: %s, revision %u, %u cores, %" PRIu32 " MHz\n",
                  ESP.getChipModel(), static_cast<unsigned>(ESP.getChipRevision()),
                  static_cast<unsigned>(ESP.getChipCores()), ESP.getCpuFreqMHz());
    Serial.printf("Arduino-ESP32: %d.%d.%d | ESP-IDF: %s | GCC: %s\n",
                  ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR,
                  ESP_ARDUINO_VERSION_PATCH, ESP.getSdkVersion(), __VERSION__);
    if (flashStatus == ESP_OK) {
        Serial.printf("Flash: %" PRIu32 " bytes (expected %" PRIu32 "): %s\n",
                      flashBytes, diagnostics::expectedFlashBytes,
                      flashBytes == diagnostics::expectedFlashBytes ? "OK" : "MISMATCH");
    } else {
        Serial.printf("Flash size unavailable: %s\n", esp_err_to_name(flashStatus));
    }
    Serial.printf("PSRAM: %s, %zu bytes (expected %" PRIu32 "): %s\n",
                  hasPsram ? "available" : "unavailable", psramBytes,
                  diagnostics::expectedPsramBytes,
                  hasPsram && psramBytes == diagnostics::expectedPsramBytes
                      ? "OK" : "MISMATCH");
    Serial.printf("Free PSRAM heap: %" PRIu32 " bytes\n", ESP.getFreePsram());
    Serial.printf("Free internal heap: %" PRIu32 " bytes\n", ESP.getFreeHeap());
}

}  // namespace

void setup() {
    Serial.begin(diagnostics::serialBaud);
}

void loop() {
    printDiagnostics();
    delay(diagnostics::reportIntervalMs);
}
