#include <Arduino.h>
#ifndef HEXAPOD_SERIAL_ONLY
#include <LittleFS.h>
#include <WiFi.h>
#endif
#include <esp_arduino_version.h>

#include "audio/bench_audio.h"
#include "communication/dashboard.h"
#include "config/diagnostics.h"
#include "diagnostics/hardware_tests.h"
#include "drivers/servo_bench.h"
#include "vision/bench_camera.h"

#ifdef HEXAPOD_SERIAL_ONLY
#include "diagnostics/serial_monitor.h"
#else
#if __has_include("config/wifi.local.h")
#include "config/wifi.local.h"
#else
constexpr char wifiSsid[] = "";
constexpr char wifiPassword[] = "";
#endif
#endif

void setup() {
    servo::begin();
    Serial.begin(diagnostics::serialBaud);
    Serial.printf("\nHexapod diagnostics | %s | Arduino-ESP32 %d.%d.%d | ESP-IDF %s | GCC %s\n",
                  ESP.getChipModel(), ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR,
                  ESP_ARDUINO_VERSION_PATCH, ESP.getSdkVersion(), __VERSION__);
#ifdef HEXAPOD_SERIAL_ONLY
    serialMonitor::begin();
#else
    const bool mounted = LittleFS.begin(false);
    if (!mounted) Serial.println("LittleFS dashboard assets unavailable");
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    if (wifiSsid[0]) WiFi.begin(wifiSsid, wifiPassword);
    else Serial.println("Set include/config/wifi.local.h before joining the diagnostic network");
    dashboard::begin(mounted);
#endif
}

void loop() {
#ifndef HEXAPOD_SERIAL_ONLY
    static bool wasConnected = false;
    static uint32_t lastReport = 0;
    const bool connected = WiFi.status() == WL_CONNECTED;
    if (connected != wasConnected) {
        if (connected) {
            WiFi.setSleep(false);
            Serial.printf("Dashboard: http://%s/\n", WiFi.localIP().toString().c_str());
        } else {
            servo::stop();
            camera::stop();
        }
        wasConnected = connected;
    }
    if (millis() - lastReport >= diagnostics::reportIntervalMs) {
        lastReport = millis();
        Serial.printf("Flash %lu bytes | PSRAM heap %lu bytes | Free internal heap %lu bytes | Wi-Fi %s\n",
                      static_cast<unsigned long>(ESP.getFlashChipSize()),
                      static_cast<unsigned long>(ESP.getPsramSize()),
                      static_cast<unsigned long>(ESP.getFreeHeap()), connected ? "connected" : "offline");
    }
#endif
    servo::update();
    audio::update();
    camera::update();
    if (!servo::armed()) bench::updateSensors();
#ifdef HEXAPOD_SERIAL_ONLY
    serialMonitor::update();
#else
    if (connected) dashboard::update();
#endif
    delay(1);
}
