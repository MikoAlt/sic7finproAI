#include "net/wifi_manager.h"

WiFiManager::EventCallback WiFiManager::onConnected_ = nullptr;
WiFiManager::EventCallback WiFiManager::onDisconnected_ = nullptr;
bool WiFiManager::wasConnected_ = false;

void WiFiManager::init(EventCallback onConnected, EventCallback onDisconnected) {
    onConnected_ = onConnected;
    onDisconnected_ = onDisconnected;
    wasConnected_ = false;
    Serial.println("[WIFI] Manager initialized");
}

void WiFiManager::connect(const char* ssid, const char* password) {
    Serial.printf("[WIFI] Connecting to %s\n", ssid);

    // Safer transition: Ensure STA mode first, then disconnect old session
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(); 
    delay(100);

    WiFi.begin(ssid, password);
    WiFi.setSleep(true);
}

void WiFiManager::disconnect() {
    Serial.println("[WIFI] Disconnecting");
    WiFi.disconnect(false);
}

void WiFiManager::enableHighPerformance() {
    // CRITICAL: We cannot disable modem sleep if BLE is active.
    // Doing so causes an immediate crash in the ESP32 WiFi/BLE coexistence layer.
    // For now, we will keep sleep enabled if we want to keep BLE alive.
    WiFi.setSleep(true); 
    Serial.println("[WIFI] High-performance restricted (Modem Sleep REQUIRED for BLE)");
}

void WiFiManager::enablePowerSave() {
    WiFi.setSleep(true);
    Serial.println("[WIFI] Power-save mode enabled");
}

bool WiFiManager::isConnected() {
    return WiFi.status() == WL_CONNECTED;
}

String WiFiManager::getIP() {
    return WiFi.localIP().toString();
}

void WiFiManager::checkStatus() {
    bool nowConnected = isConnected();

    if (nowConnected && !wasConnected_) {
        Serial.printf("[WIFI] Connected! IP: %s\n", getIP().c_str());
        if (onConnected_) onConnected_();
    } else if (!nowConnected && wasConnected_) {
        Serial.println("[WIFI] Disconnected");
        if (onDisconnected_) onDisconnected_();
    }

    wasConnected_ = nowConnected;
}
