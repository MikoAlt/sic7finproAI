#include "net/espnow.h"

ESPNowProtocol::StatusCallback ESPNowProtocol::onCameraStatus_ = nullptr;
uint8_t ESPNowProtocol::broadcastAddr_[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
static void onReceive(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
    const uint8_t* mac = info->src_addr;
#else
static void onReceive(const uint8_t* mac, const uint8_t* data, int len) {
#endif
    struct_message rx;
    memcpy(&rx, data, sizeof(rx));

    Serial.printf("[ESPNOW] Received type %d\n", rx.type);

    if (rx.type == PKT_STATUS && ESPNowProtocol::onCameraStatus_) {
        Serial.printf("[ESPNOW] Camera IP: %s\n", rx.payload);
        ESPNowProtocol::onCameraStatus_(rx.payload);
    }
}

bool ESPNowProtocol::init(StatusCallback onCameraStatus) {
    onCameraStatus_ = onCameraStatus;

    int retries = 5;
    while (esp_now_init() != ESP_OK && retries-- > 0) {
        Serial.println("[ESPNOW] Init failed, retrying...");
        delay(100);
    }

    if (retries < 0) {
        Serial.println("[ESPNOW] Init failed after 5 retries");
        return false;
    }

    esp_now_register_recv_cb(onReceive);

    esp_now_peer_info_t peer;
    memset(&peer, 0, sizeof(peer));
    memcpy(peer.peer_addr, broadcastAddr_, 6);
    peer.channel = 0;
    peer.encrypt = false;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    peer.ifidx = WIFI_IF_STA;
#endif
    esp_now_add_peer(&peer);

    Serial.println("[ESPNOW] Initialized");
    return true;
}

void ESPNowProtocol::broadcastSessionStart(const char* ssid, const char* pass,
                                            const char* room, int delay, const char* backendIp) {
    struct_message tx;
    tx.type = PKT_SESSION_START;
    snprintf(tx.payload, sizeof(tx.payload), "%s,%s,%s,%d,%s", 
             ssid, pass, room, delay, backendIp);

    Serial.printf("[ESPNOW] Broadcasting session start\n");
    esp_now_send(broadcastAddr_, (uint8_t*)&tx, sizeof(tx));
}

void ESPNowProtocol::broadcastSessionStop() {
    struct_message tx;
    tx.type = PKT_SESSION_STOP;
    strcpy(tx.payload, "EVICT");

    Serial.println("[ESPNOW] Broadcasting session stop");
    esp_now_send(broadcastAddr_, (uint8_t*)&tx, sizeof(tx));
}
