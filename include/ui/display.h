#ifndef DISPLAY_H
#define DISPLAY_H

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config/pins.h"
#include "app/state.h"

struct DisplayData {
    AppState state;
    uint32_t passkey;
    int authCountdown;
    String myIp;
    String cameraIp;
    int audioLevel;
    int heartbeat;
};

class Display {
public:
    static bool init();
    static void update(const DisplayData& data);
    static void showMessage(const char* msg, int textSize = 1);

private:
    static SemaphoreHandle_t mutex_;
};

#endif
