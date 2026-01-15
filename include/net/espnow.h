#ifndef ESPNOW_PROTOCOL_H
#define ESPNOW_PROTOCOL_H

#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include "config/protocol.h"

class ESPNowProtocol {
public:
    using StatusCallback = void(*)(const char* ip);

    static bool init(StatusCallback onCameraStatus);
    static void broadcastSessionStart(const char* ssid, const char* pass, 
                                       const char* room, int delay, const char* backendIp);
    static void broadcastSessionStop();

    static StatusCallback onCameraStatus_;

private:
    static uint8_t broadcastAddr_[6];
};

#endif
