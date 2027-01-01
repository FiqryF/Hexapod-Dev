#include "vision/bench_camera.h"

#include <atomic>
#include <esp_camera.h>
#include <esp_http_server.h>
#include <esp_log.h>
#include <img_converters.h>
#include <stdlib.h>

#include "config/hardware.h"

namespace camera {
namespace {

std::atomic<bool> enabled{false}, streaming{false};
std::atomic<unsigned> fpsTenths{0}, frameError{0};
unsigned sensorPid = 0;
unsigned probeWidth = 0, probeHeight = 0;
size_t probeBytes = 0;
bool initialized = false, isVga = false, captured = false, sensorNeedsRgb565 = false;
std::atomic<bool> frameReceived{false};
httpd_handle_t server = nullptr;
SemaphoreHandle_t frameLock = nullptr;

esp_err_t unavailable(httpd_req_t* request) {
    httpd_resp_set_status(request, "503 Service Unavailable");
    return httpd_resp_sendstr(request, "Camera unavailable");
}

bool encodeJpeg(camera_fb_t* frame, const uint8_t*& data, size_t& len, uint8_t*& allocated) {
    allocated = nullptr;
    if (!frame) return false;
    if (frame->format == PIXFORMAT_JPEG) {
        data = frame->buf;
        len = frame->len;
    } else {
        if (!frame2jpg(frame, 80, &allocated, &len) || !allocated) return false;
        data = allocated;
    }
    return len >= 4 && data[0] == 0xff && data[1] == 0xd8 &&
        data[len - 2] == 0xff && data[len - 1] == 0xd9;
}

// ponytail: one MJPEG client. Add a shared frame publisher if multiple viewers are needed.
esp_err_t stream(httpd_req_t* request) {
    if (xSemaphoreTake(frameLock, 0) != pdTRUE) return unavailable(request);
    if (!enabled) {
        xSemaphoreGive(frameLock);
        return unavailable(request);
    }
    streaming = true;
    httpd_resp_set_type(request, "multipart/x-mixed-replace;boundary=frame");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    auto startMs = millis();
    unsigned frames = 0;
    esp_err_t sent = ESP_OK;
    while (enabled && sent == ESP_OK) {
        camera_fb_t* frame = esp_camera_fb_get();
        if (!frame) {
            frameError = ESP_FAIL;
            break;
        }
        const uint8_t* data = nullptr;
        size_t len = 0;
        uint8_t* allocated = nullptr;
        if (!encodeJpeg(frame, data, len, allocated)) {
            free(allocated);
            esp_camera_fb_return(frame);
            frameError = ESP_FAIL;
            break;
        }
        frameError = 0;
        frameReceived = true;
        char header[100];
        const int length = snprintf(header, sizeof(header),
            "\r\n--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
            static_cast<unsigned>(len));
        sent = httpd_resp_send_chunk(request, header, length);
        if (sent == ESP_OK) sent = httpd_resp_send_chunk(request,
            reinterpret_cast<const char*>(data), len);
        free(allocated);
        esp_camera_fb_return(frame);
        if (sent != ESP_OK) break;
        ++frames;
        const auto elapsed = millis() - startMs;
        if (elapsed >= 1000) {
            fpsTenths = frames * 10000 / elapsed;
            startMs = millis();
            frames = 0;
        }
        vTaskDelay(pdMS_TO_TICKS(35) + 1);
    }
    fpsTenths = 0;
    streaming = false;
    xSemaphoreGive(frameLock);
    if (sent == ESP_OK) httpd_resp_send_chunk(request, nullptr, 0);
    return sent;
}

esp_err_t snapshot(httpd_req_t* request) {
    httpd_resp_set_hdr(request, "Access-Control-Allow-Origin", "*");
    if (xSemaphoreTake(frameLock, 0) != pdTRUE) return unavailable(request);
    if (!enabled) {
        xSemaphoreGive(frameLock);
        return unavailable(request);
    }
    camera_fb_t* frame = esp_camera_fb_get();
    const uint8_t* data = nullptr;
    size_t len = 0;
    uint8_t* allocated = nullptr;
    esp_err_t sent;
    if (encodeJpeg(frame, data, len, allocated)) {
        frameReceived = true;
        frameError = 0;
        httpd_resp_set_type(request, "image/jpeg");
        httpd_resp_set_hdr(request, "Cache-Control", "no-store");
        httpd_resp_set_hdr(request, "Content-Disposition", "attachment; filename=hexapod.jpg");
        sent = httpd_resp_send(request, reinterpret_cast<const char*>(data), len);
    } else {
        frameError = ESP_FAIL;
        sent = httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "JPEG capture failed");
    }
    free(allocated);
    if (frame) esp_camera_fb_return(frame);
    xSemaphoreGive(frameLock);
    return sent;
}

bool startHttp() {
    if (server) return true;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 81;
    config.ctrl_port = 32769;
    config.task_priority = 1;
    config.core_id = 1;
    config.stack_size = 6144;
    config.send_wait_timeout = 5;
    config.recv_wait_timeout = 2;
    if (httpd_start(&server, &config) != ESP_OK) return false;
    httpd_uri_t route{};
    route.method = HTTP_GET;
    route.uri = "/stream";
    route.handler = stream;
    const auto a = httpd_register_uri_handler(server, &route);
    route.uri = "/capture";
    route.handler = snapshot;
    if (a == ESP_OK && httpd_register_uri_handler(server, &route) == ESP_OK) return true;
    httpd_stop(server);
    server = nullptr;
    return false;
}

bool enableCapture(bool vga, bool streamOverHttp) {
    if (!hardware::cameraConfirmed || !hardware::validPins(hardware::servoWiringConfirmed)) return false;
    if (!psramFound()) {
        frameError = ESP_ERR_NO_MEM;
        return false;
    }
    if (!frameLock) frameLock = xSemaphoreCreateMutex();
    if (!frameLock || xSemaphoreTake(frameLock, 0) != pdTRUE) return false;

    enabled = false;
    esp_log_level_set("cam_hal", ESP_LOG_NONE);
    if (initialized && isVga != vga) {
        esp_camera_deinit();
        initialized = false;
    }
    if (!initialized) {
        camera_config_t config{};
        config.pin_xclk = hardware::xclk;
        config.pin_pclk = hardware::pclk;
        config.pin_vsync = hardware::vsync;
        config.pin_href = hardware::href;
        config.pin_sccb_sda = hardware::siod;
        config.pin_sccb_scl = hardware::sioc;
        config.pin_pwdn = hardware::pwdn;
        config.pin_reset = hardware::reset;
        config.pin_d0 = hardware::cameraData[0];
        config.pin_d1 = hardware::cameraData[1];
        config.pin_d2 = hardware::cameraData[2];
        config.pin_d3 = hardware::cameraData[3];
        config.pin_d4 = hardware::cameraData[4];
        config.pin_d5 = hardware::cameraData[5];
        config.pin_d6 = hardware::cameraData[6];
        config.pin_d7 = hardware::cameraData[7];
        config.ledc_timer = LEDC_TIMER_0;
        config.ledc_channel = LEDC_CHANNEL_0;
        config.xclk_freq_hz = sensorNeedsRgb565 ? 12000000 : 20000000;
        config.pixel_format = sensorNeedsRgb565 ? PIXFORMAT_RGB565 : PIXFORMAT_JPEG;
        config.frame_size = vga ? FRAMESIZE_VGA : FRAMESIZE_QVGA;
        config.fb_count = 2;
        config.fb_location = CAMERA_FB_IN_PSRAM;
        config.grab_mode = CAMERA_GRAB_LATEST;
        config.jpeg_quality = 15;
        esp_err_t result = esp_camera_init(&config);
        if (!sensorNeedsRgb565 && result == ESP_ERR_NOT_SUPPORTED) {
            sensorNeedsRgb565 = true;
            config.xclk_freq_hz = 12000000;
            config.pixel_format = PIXFORMAT_RGB565;
            result = esp_camera_init(&config);
        }
        initialized = result == ESP_OK;
        frameError = result;
    }
    if (initialized) {
        auto* sensor = esp_camera_sensor_get();
        if (sensor) sensorPid = sensor->id.PID;
        if (sensor && (!streamOverHttp || startHttp())) {
            isVga = vga;
            frameError = 0;
            frameReceived = false;
            probeWidth = probeHeight = 0;
            probeBytes = 0;
            enabled = true;
            captured = true;
        } else {
            frameError = ESP_FAIL;
        }
    }
    xSemaphoreGive(frameLock);
    return enabled;
}

}  // namespace

bool start(bool vga) { return enableCapture(vga, true); }

void stop() { enabled = false; }

void update() {
    if (enabled || !initialized || xSemaphoreTake(frameLock, 0) != pdTRUE) return;
    const auto status = esp_camera_deinit();
    initialized = false;
    if (status != ESP_OK) frameError = status;
    xSemaphoreGive(frameLock);
}

void probe() {
    if (enabled || !enableCapture(false, false)) return;
    if (xSemaphoreTake(frameLock, 0) == pdTRUE) {
        auto* frame = esp_camera_fb_get();
        const uint8_t* data = nullptr;
        size_t len = 0;
        uint8_t* allocated = nullptr;
        const bool jpeg = encodeJpeg(frame, data, len, allocated);
        frameReceived = jpeg;
        frameError = jpeg ? 0 : ESP_FAIL;
        if (jpeg) {
            probeWidth = frame->width;
            probeHeight = frame->height;
            probeBytes = len;
        }
        free(allocated);
        if (frame) esp_camera_fb_return(frame);
        enabled = false;
        xSemaphoreGive(frameLock);
    } else {
        enabled = false;
    }
}

Reading reading() {
    const auto state = frameError ? bench::Status::Fail :
        frameReceived ? bench::Status::Pass : captured ? bench::Status::Warning : bench::Status::Untested;
    return {state, enabled, streaming,
            probeBytes ? probeWidth : captured ? (isVga ? 640u : 320u) : 0u,
            probeBytes ? probeHeight : captured ? (isVga ? 480u : 240u) : 0u,
            sensorPid, frameError, fpsTenths / 10.0f, probeBytes};
}

}  // namespace camera
