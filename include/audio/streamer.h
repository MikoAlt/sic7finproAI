#ifndef AUDIO_STREAMER_H
#define AUDIO_STREAMER_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "config/audio.h"
#include "audio/ring_buffer.h"

class AudioStreamer {
public:
    using SendCallback = bool(*)(const uint8_t* data, size_t len);

    static bool init(RingBuffer<AUDIO_RING_BUFFER_SIZE>* buffer, SendCallback sendFn);
    static void start();
    static void stop();
    static void resetSession();
    static bool isRunning();

private:
    static void streamTask(void* param);

    static RingBuffer<AUDIO_RING_BUFFER_SIZE>* ringBuffer_;
    static SendCallback sendCallback_;
    static TaskHandle_t taskHandle_;
    static volatile bool running_;
    static uint16_t seqNum_;
    static uint32_t sessionStart_;
};

#endif
