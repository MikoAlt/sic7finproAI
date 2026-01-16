#include "audio/streamer.h"

RingBuffer<AUDIO_RING_BUFFER_SIZE>* AudioStreamer::ringBuffer_ = nullptr;
AudioStreamer::SendCallback AudioStreamer::sendCallback_ = nullptr;
TaskHandle_t AudioStreamer::taskHandle_ = nullptr;
volatile bool AudioStreamer::running_ = false;
uint16_t AudioStreamer::seqNum_ = 0;
uint32_t AudioStreamer::sessionStart_ = 0;

static uint8_t packetBuffer[AUDIO_HEADER_SIZE + AUDIO_CHUNK_SIZE];

bool AudioStreamer::init(RingBuffer<AUDIO_RING_BUFFER_SIZE>* buffer, SendCallback sendFn) {
    ringBuffer_ = buffer;
    sendCallback_ = sendFn;

    // Increase priority to 10 to ensure audio drain keeps up with I2S
    xTaskCreatePinnedToCore(streamTask, "AudioStream", 4096, NULL, 10, &taskHandle_, 0);
    
    // Serial.println("[STREAMER] Initialized");
    return true;
}

void AudioStreamer::streamTask(void* param) {
    // Serial.printf("[STREAMER] Task started on Core %d\n", xPortGetCoreID());

    while (true) {
        if (running_ && ringBuffer_ && sendCallback_) {
            size_t available = ringBuffer_->available();

            // Burst Drain: Process as many chunks as possible without yielding
            if (available >= AUDIO_CHUNK_SIZE) {
                size_t bytesRead = ringBuffer_->read(packetBuffer + AUDIO_HEADER_SIZE, AUDIO_CHUNK_SIZE);

                if (bytesRead > 0) {
                    uint32_t timestamp = millis() - sessionStart_;

                    packetBuffer[0] = (seqNum_ >> 8) & 0xFF;
                    packetBuffer[1] = seqNum_ & 0xFF;
                    packetBuffer[2] = (timestamp >> 24) & 0xFF;
                    packetBuffer[3] = (timestamp >> 16) & 0xFF;
                    packetBuffer[4] = (timestamp >> 8) & 0xFF;
                    packetBuffer[5] = timestamp & 0xFF;

                    // Only send if callback allows (which should check connection)
                    if (sendCallback_) {
                         bool sent = sendCallback_(packetBuffer, AUDIO_HEADER_SIZE + bytesRead);
                         if (!sent) {
                             // If send failed (e.g. not connected), yield to let network stack recover
                             vTaskDelay(pdMS_TO_TICKS(10));
                         }
                    }

                    // static uint32_t count = 0;
                    // if (count++ % 100 == 0) {
                    //     Serial.printf("[STREAMER] seq=%u ts=%lu len=%u %s\n", 
                    //                   seqNum_, timestamp, bytesRead, sent ? "OK" : "FAIL");
                    // }

                    seqNum_++;
                    // NO YIELD here - loop back immediately to check for more data!
                }
            } else {
                // Not enough data for a chunk, allow other tasks to run
                vTaskDelay(pdMS_TO_TICKS(5));
            }
        } else {
            vTaskDelay(pdMS_TO_TICKS(50));
        }
        // NO unconditional taskYIELD() at the bottom
    }
}

void AudioStreamer::start() {
    if (!running_) {
        resetSession();
        running_ = true;
        // Serial.println("[STREAMER] Started");
    }
}

void AudioStreamer::stop() {
    if (running_) {
        running_ = false;
        // Serial.println("[STREAMER] Stopped");
    }
}

void AudioStreamer::resetSession() {
    seqNum_ = 0;
    sessionStart_ = millis();
    // Serial.println("[STREAMER] Session reset");
}

bool AudioStreamer::isRunning() {
    return running_;
}
