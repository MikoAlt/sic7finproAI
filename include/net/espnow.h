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
    static bool broadcastSessionStart(const char* ssid, const char* pass, 
                                      const char* room, int delay, const char* backendIp);
    static void broadcastSessionStop();
    static bool broadcastWithRetry(PacketType type, const char* payload, size_t len);

private:
    static StatusCallback onCameraStatus_;
    static uint8_t broadcastAddr_[6];
    
    // reliability
    static volatile bool ackReceived_;
    static volatile uint8_t ackSeq_;
    static uint8_t currentSeq_;
    
    friend void onReceive(const uint8_t* mac, const uint8_t* data, int len);
    friend void onSend(const uint8_t* mac, esp_now_send_status_t status);
};

#endif
