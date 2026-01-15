#ifndef MICROPHONE_H
#define MICROPHONE_H

#include <Arduino.h>
#include <driver/i2s.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "config/pins.h"
#include "config/audio.h"
#include "audio/ring_buffer.h"

class Microphone {
public:
    static bool init(RingBuffer<AUDIO_RING_BUFFER_SIZE>* buffer);
    static void start();
    static void stop();
    static bool isRunning();
    static int getLastPeak();

private:
    static void captureTask(void* param);

    static RingBuffer<AUDIO_RING_BUFFER_SIZE>* ringBuffer_;
    static TaskHandle_t taskHandle_;
    static volatile bool running_;
    static volatile int lastPeak_;
};

#endif
