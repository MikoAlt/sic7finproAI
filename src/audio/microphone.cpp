#include "audio/microphone.h"

RingBuffer<AUDIO_RING_BUFFER_SIZE>* Microphone::ringBuffer_ = nullptr;
TaskHandle_t Microphone::taskHandle_ = nullptr;
volatile bool Microphone::running_ = false;
volatile int Microphone::lastPeak_ = 0;

static int16_t rawBuffer[AUDIO_CHUNK_SIZE * 2]; // Stereo buffer
static int16_t outBuffer[AUDIO_CHUNK_SIZE];     // Mono output

bool Microphone::init(RingBuffer<AUDIO_RING_BUFFER_SIZE>* buffer) {
    if (!buffer) return false;
    ringBuffer_ = buffer;

    i2s_config_t config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate = AUDIO_SAMPLE_RATE, 
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT, 
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = AUDIO_DMA_BUF_COUNT,
        .dma_buf_len = AUDIO_DMA_BUF_LEN,
        .use_apll = true, 
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0
    };

    i2s_pin_config_t pins = {
        .bck_io_num = I2S_SCK,
        .ws_io_num = I2S_WS,
        .data_out_num = -1,
        .data_in_num = I2S_SD
    };

    if (i2s_driver_install(I2S_NUM_0, &config, 0, NULL) != ESP_OK) {
        Serial.println("[MIC] Driver install failed");
        return false;
    }

    if (i2s_set_pin(I2S_NUM_0, &pins) != ESP_OK) {
        Serial.println("[MIC] Pin config failed");
        return false;
    }

    // Stop immediately so we don't consume power or buffer until start()
    i2s_stop(I2S_NUM_0);

    Serial.println("[MIC] Initialized (DMA Allocated)");
    return true;
}

void Microphone::captureTask(void* param) {
    Serial.printf("[MIC] Capture task started on Core %d\n", xPortGetCoreID());

    // We read a block of samples. 
    // Since hardware runs 2x fast (96k effective), we will process 2 I2S frames for every 1 output sample.
    const size_t bytesToRead = AUDIO_CHUNK_SIZE * 2; // e.g. 4096 bytes

    // DC Blocker state
    float last_x = 0;
    float last_y = 0;
    const float alpha = 0.995;

    while (running_) { // Check running flag
        if (ringBuffer_) {
            size_t bytesRead = 0;
            esp_err_t result = i2s_read(I2S_NUM_0, rawBuffer, bytesToRead, 
                                        &bytesRead, pdMS_TO_TICKS(100));

            if (result == ESP_OK && bytesRead > 0) {
                // Ensure we have aligned samples
                size_t stereoSamples = bytesRead / 4; // 4 bytes per stereo frame
                // We will produce half as many output samples
                size_t outputCount = 0;
                int32_t peak = 0;

                // Loop 2 frames at a time for decimation
                for (size_t i = 0; i < stereoSamples; i += 2) {
                    if (i + 1 >= stereoSamples) break;

                    // Read 2 consecutive Left samples (skip Right/Garbage)
                    // Frame i:   [Left, Right] -> rawBuffer[i*2]
                    // Frame i+1: [Left, Right] -> rawBuffer[(i+1)*2]
                    
                    int16_t s1 = rawBuffer[i * 2];
                    int16_t s2 = rawBuffer[(i + 1) * 2];

                    // Average them (Downsample 96k -> 48k)
                    float avgSample = (s1 + s2) / 2.0f;

                    // DC Block Filter
                    float current_x = avgSample;
                    float current_y = current_x - last_x + alpha * last_y;
                    
                    last_x = current_x;
                    last_y = current_y;

                    // Apply +30dB Gain (10^(30/20) = 31.6x)
                    current_y *= 31.6228f;

                    // Clip to int16 range
                    if (current_y > 32767) current_y = 32767;
                    if (current_y < -32768) current_y = -32768;

                    outBuffer[outputCount] = (int16_t)current_y;
                    
                    int absVal = abs(outBuffer[outputCount]);
                    if (absVal > peak) peak = absVal;
                    
                    outputCount++;
                }
                lastPeak_ = peak;

                if (!ringBuffer_->write((uint8_t*)outBuffer, outputCount * 2)) {
                    static uint32_t lastWarn = 0;
                    if (millis() - lastWarn > 1000) {
                        Serial.println("[MIC] Ring buffer overflow");
                        lastWarn = millis();
                    }
                }
            }
        } else {
            vTaskDelay(pdMS_TO_TICKS(50));
        }
    }
    // Loop exit (running_ == false)
    vTaskDelete(NULL);
}

void Microphone::start() {
    if (running_) return;

    i2s_start(I2S_NUM_0);
    
    running_ = true;
    xTaskCreatePinnedToCore(captureTask, "MicCapture", 8192, NULL, 5, &taskHandle_, 1);
    
    Serial.println("[MIC] Started (Resumed)");
}

void Microphone::stop() {
    if (!running_) return;
    
    running_ = false;
    // Allow task loop to break and delete itself
    delay(100);
    taskHandle_ = nullptr;

    i2s_stop(I2S_NUM_0);
    Serial.println("[MIC] Stopped (Paused)");
}

bool Microphone::isRunning() {
    return running_;
}

int Microphone::getLastPeak() {
    return lastPeak_;
}
