#include "net/espnow.h"

ESPNowProtocol::StatusCallback ESPNowProtocol::onCameraStatus_ = nullptr;
uint8_t ESPNowProtocol::broadcastAddr_[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};


volatile bool ESPNowProtocol::ackReceived_ = false;
volatile uint8_t ESPNowProtocol::ackSeq_ = 0;
uint8_t ESPNowProtocol::currentSeq_ = 0;

void onSend(const uint8_t* mac, esp_now_send_status_t status) {
    // Optional: Could track delivery status here
}

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
void onReceive(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
    const uint8_t* mac = info->src_addr;
#else
void onReceive(const uint8_t* mac, const uint8_t* data, int len) {
#endif
    if (len != sizeof(struct_message)) return;

    struct_message rx;
    memcpy(&rx, data, sizeof(rx));

    if (rx.type == PKT_ACK) {
        ESPNowProtocol::ackReceived_ = true;
        ESPNowProtocol::ackSeq_ = rx.seq;
        Serial.printf("[ESPNOW] Received ACK for seq %d\n", rx.seq);
        return;
    }

    Serial.printf("[ESPNOW] Received type %d\n", rx.type);

    if (rx.type == PKT_STATUS && ESPNowProtocol::onCameraStatus_) {
        Serial.printf("[ESPNOW] Camera IP: %s\n", rx.payload);
        ESPNowProtocol::onCameraStatus_(rx.payload);
    }
}

bool ESPNowProtocol::init(StatusCallback onCameraStatus) {
    onCameraStatus_ = onCameraStatus;
    ackReceived_ = false;
    currentSeq_ = 0;

    // Retry init logic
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
    esp_now_register_send_cb(onSend);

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

bool ESPNowProtocol::broadcastWithRetry(PacketType type, const char* payload, size_t len) {
    struct_message tx;
    tx.type = type;
    tx.seq = ++currentSeq_;
    
    if (payload && len > 0) {
        size_t maxLen = sizeof(tx.payload) - 1;
        if (len > maxLen) len = maxLen;
        memcpy(tx.payload, payload, len);
        tx.payload[len] = 0;
    } else {
        tx.payload[0] = 0;
    }

    for (int i = 0; i < 5; i++) { // 5 retries
        ackReceived_ = false;
        esp_now_send(broadcastAddr_, (uint8_t*)&tx, sizeof(tx));
        
        unsigned long start = millis();
        while (millis() - start < 200) { // 200ms timeout
            if (ackReceived_ && ackSeq_ == tx.seq) {
                return true;
            }
            delay(5);
        }
        Serial.printf("[ESPNOW] Retry %d for seq %d\n", i + 1, tx.seq);
    }
    
    return false;
}

bool ESPNowProtocol::broadcastSessionStart(const char* ssid, const char* pass,
                                            const char* room, int delay, const char* backendIp) {
    char payload[126];
    snprintf(payload, sizeof(payload), "%s,%s,%s,%d,%s", 
             ssid, pass, room, delay, backendIp);
             
    Serial.println("[ESPNOW] Broadcasting Session Start...");
    return broadcastWithRetry(PKT_SESSION_START, payload, strlen(payload));
}

void ESPNowProtocol::broadcastSessionStop() {
    Serial.println("[ESPNOW] Broadcasting Session Stop...");
    broadcastWithRetry(PKT_SESSION_STOP, "EVICT", 5);
}
