#include "audio/bench_audio.h"

#include <LittleFS.h>
#include <driver/i2s.h>
#include <esp_timer.h>

#include "config/hardware.h"

namespace audio {
namespace {

constexpr unsigned sampleHz = 8000, recordSeconds = 2, samples = sampleHz * recordSeconds;
constexpr unsigned outputHz = 16000, toneSamples = outputHz * 350 / 1000;
int16_t* recordingData = nullptr;
size_t recorded = 0, totalSamples = 0;
uint32_t recordingId = 0, voiceJobId = 0, measuredRate = 0, recordingRate = sampleHz;
int64_t recordStart = 0, sampleWindowStart = 0;
bool micRunning = false, recordingActive = false, voiceJob = false;
bool calibrated = false;
unsigned calibrationLeft = 0, floorSum = 0, waveIndex = 0;
uint16_t level = 0, noiseFloor = 0;
int16_t wave[64]{};
int32_t dc = 2048 * 64;
portMUX_TYPE micLock = portMUX_INITIALIZER_UNLOCKED;
TaskHandle_t micWorker = nullptr;
esp_timer_handle_t micClock = nullptr;

bench::Status amp = bench::Status::Untested;
bool installed = false, playing = false;
File pcm;
unsigned volume = 0, tonePosition = 0;
int16_t output[128]{};
size_t outputOffset = 0, outputBytes = 0;

void sampleMic(void*) {
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        const int32_t raw = analogRead(hardware::mic);
        dc += raw - dc / 64;
        const int16_t centered = (raw - dc / 64) * 8;
        const auto now = esp_timer_get_time();
        portENTER_CRITICAL(&micLock);
        if (!sampleWindowStart) sampleWindowStart = now;
        ++totalSamples;
        if (now - sampleWindowStart >= 1000000) {
            measuredRate = totalSamples * 1000000ULL / (now - sampleWindowStart);
            sampleWindowStart = now;
            totalSamples = 0;
        }
        static unsigned decimate = 0;
        if (++decimate == 4) {
            decimate = 0;
            wave[waveIndex++ % 64] = centered;
            level = (level * 15 + abs(centered)) / 16;
        }
        if (calibrationLeft) {
            floorSum += abs(centered);
            if (!--calibrationLeft) {
                noiseFloor = floorSum / sampleHz;
                calibrated = true;
            }
        }
        if (recordingActive) {
            recordingData[recorded++] = centered;
            if (recorded == samples || now - recordStart >= recordSeconds * 1000000LL) {
                recordingActive = false;
                ++recordingId;
                voiceJobId = voiceJob ? recordingId : 0;
                recordingRate = recorded * 1000000ULL / (now > recordStart ? now - recordStart : 1);
            }
        }
        portEXIT_CRITICAL(&micLock);
    }
}

void requestSample(void*) { xTaskNotifyGive(micWorker); }

void closePlayback() {
    if (pcm) pcm.close();
    i2s_zero_dma_buffer(I2S_NUM_1);
    i2s_stop(I2S_NUM_1);
    playing = false;
}

bool startSpeaker() {
    if (installed) return true;
    if (!hardware::speakerConfirmed || !hardware::validPins(hardware::servoWiringConfirmed)) return false;
    i2s_config_t config{};
    config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
    config.sample_rate = outputHz;
    config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    config.dma_buf_count = 4;
    config.dma_buf_len = 128;
    config.tx_desc_auto_clear = true;
    i2s_pin_config_t pins{};
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = hardware::bclk;
    pins.ws_io_num = hardware::lrc;
    pins.data_out_num = hardware::dout;
    pins.data_in_num = I2S_PIN_NO_CHANGE;
    if (i2s_driver_install(I2S_NUM_1, &config, 0, nullptr) != ESP_OK) return false;
    if (i2s_set_pin(I2S_NUM_1, &pins) != ESP_OK) {
        i2s_driver_uninstall(I2S_NUM_1);
        return false;
    }
    installed = true;
    return true;
}

}  // namespace

void startMic() {
    if (micRunning || !hardware::microphoneConfirmed ||
        !hardware::validPins(hardware::servoWiringConfirmed)) return;
    if (!recordingData) recordingData = static_cast<int16_t*>(ps_malloc(samples * 2));
    analogReadResolution(12);
    analogSetPinAttenuation(hardware::mic, ADC_11db);
    dc = analogRead(hardware::mic) * 64;
    if (xTaskCreate(sampleMic, "mic_adc", 3072, nullptr, 2, &micWorker) != pdPASS) return;
    esp_timer_create_args_t options{};
    options.callback = requestSample;
    options.name = "mic_clock";
    options.skip_unhandled_events = true;
    micRunning = esp_timer_create(&options, &micClock) == ESP_OK &&
        esp_timer_start_periodic(micClock, 1000000 / sampleHz) == ESP_OK;
    if (!micRunning) {
        if (micClock) esp_timer_delete(micClock);
        micClock = nullptr;
        vTaskDelete(micWorker);
    }
}

Reading reading() {
    Reading result{};
    portENTER_CRITICAL(&micLock);
    result.status = !hardware::microphoneConfirmed ? bench::Status::Untested :
        !micRunning ? bench::Status::Fail : !recordingData || !calibrated ?
        bench::Status::Warning : bench::Status::Pass;
    result.level = level;
    result.floor = noiseFloor;
    for (unsigned i = 0; i < 64; ++i) result.wave[i] = wave[(waveIndex + i) % 64];
    result.recording = recordingActive ? 0 : recordingId;
    result.voiceJob = recordingActive ? 0 : voiceJobId;
    result.rate = measuredRate;
    result.recordingNow = recordingActive;
    result.calibrating = calibrationLeft != 0;
    portEXIT_CRITICAL(&micLock);
    return result;
}

bool record(bool listenForHi) {
    if (!micRunning || !recordingData || playing) return false;
    portENTER_CRITICAL(&micLock);
    const bool canRecord = !recordingActive && !calibrationLeft;
    if (canRecord) {
        recorded = 0;
        recordingActive = true;
        voiceJob = listenForHi;
        recordStart = esp_timer_get_time();
    }
    portEXIT_CRITICAL(&micLock);
    return canRecord;
}

bool calibrate() {
    if (!micRunning || playing) return false;
    portENTER_CRITICAL(&micLock);
    const bool allowed = !recordingActive;
    if (allowed) {
        floorSum = 0;
        calibrationLeft = sampleHz;
    }
    portEXIT_CRITICAL(&micLock);
    return allowed;
}

size_t recordingSize(uint32_t id) {
    portENTER_CRITICAL(&micLock);
    const size_t size = id && id == recordingId && !recordingActive && recordingData ?
        44 + recorded * 2 : 0;
    portEXIT_CRITICAL(&micLock);
    return size;
}

void sendRecording(Client& client) {
    const uint32_t bytes = recorded * 2;
    const auto wavRate = recordingRate;
    const uint32_t header[] = {0x46464952, 36 + bytes, 0x45564157, 0x20746D66,
        16, 0x00010001, wavRate, wavRate * 2, 0x00100002, 0x61746164, bytes};
    client.write(reinterpret_cast<const uint8_t*>(header), sizeof(header));
    client.write(reinterpret_cast<const uint8_t*>(recordingData), bytes);
}

bool play(bool greeting, unsigned requestedVolume) {
    if (!hardware::speakerConfirmed || playing || reading().recordingNow || !requestedVolume ||
        requestedVolume > hardware::speakerMaxVolume) return false;
    if (greeting) {
        pcm = LittleFS.open("/halo.pcm", "r");
        if (!pcm || pcm.size() == 0) {
            amp = bench::Status::Fail;
            return false;
        }
    }
    if (!startSpeaker() || i2s_start(I2S_NUM_1) != ESP_OK) {
        if (pcm) pcm.close();
        amp = bench::Status::Fail;
        return false;
    }
    volume = requestedVolume;
    tonePosition = 0;
    outputOffset = outputBytes = 0;
    playing = true;
    amp = bench::Status::Warning;
    return true;
}

bool speakerBusy() { return playing; }
bench::Status speakerStatus() { return amp; }

void update() {
    if (!playing) return;
    constexpr unsigned frameCount = sizeof(output) / sizeof(output[0]) / 2;
    static int64_t drainUntil = 0;
    if (!outputBytes) {
        unsigned count = 0;
        for (; count < frameCount; ++count) {
            int16_t sample;
            if (pcm) {
                if (pcm.read(reinterpret_cast<uint8_t*>(&sample), sizeof(sample)) != sizeof(sample)) break;
            } else {
                if (tonePosition == toneSamples) break;
                const auto envelope = min(160u, min(tonePosition, toneSamples - tonePosition));
                sample = sinf(2 * PI * 660 * tonePosition++ / outputHz) * 10000 * envelope / 160;
            }
            output[2 * count] = output[2 * count + 1] = sample * int(volume) / 100;
        }
        if (!count) {
            if (esp_timer_get_time() >= drainUntil) {
                closePlayback();
                amp = bench::Status::Pass;
            }
            return;
        }
        outputOffset = 0;
        outputBytes = count * 2 * sizeof(int16_t);
    }
    size_t written = 0;
    if (i2s_write(I2S_NUM_1, reinterpret_cast<const uint8_t*>(output) + outputOffset,
                  outputBytes, &written, 0) != ESP_OK) {
        closePlayback();
        amp = bench::Status::Fail;
        return;
    }
    outputOffset += written;
    outputBytes -= written;
    if (written) drainUntil = esp_timer_get_time() + 40000;
}

}  // namespace audio
