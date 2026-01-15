#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>

class WiFiManager {
public:
    using EventCallback = void(*)(void);

    static void init(EventCallback onConnected, EventCallback onDisconnected);
    static void connect(const char* ssid, const char* password);
    static void disconnect();
    static void enableHighPerformance();
    static void enablePowerSave();
    static bool isConnected();
    static String getIP();
    static void checkStatus();

private:
    static EventCallback onConnected_;
    static EventCallback onDisconnected_;
    static bool wasConnected_;
};

#endif
