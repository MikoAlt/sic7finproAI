#ifndef APP_EVENTS_H
#define APP_EVENTS_H

#include <Arduino.h>

enum class EventType {
    NONE,
    BLE_CLIENT_CONNECTED,
    BLE_CLIENT_DISCONNECTED,
    BLE_AUTH_SUCCESS,
    BLE_AUTH_FAILED,
    BLE_SESSION_RECEIVED,
    WIFI_CONNECTED,
    WIFI_DISCONNECTED,
    WIFI_FAILED,
    WS_CONNECTED,
    WS_DISCONNECTED,
    AUDIO_CHUNK_READY,
    CAMERA_DISCOVERED,
    ERROR_OCCURRED
};

struct SessionConfig {
    char ssid[33];
    char password[65];
    char roomId[65];
    char backendIp[16];
    int captureDelay;
};

struct AppEvent {
    EventType type;
    union {
        SessionConfig session;
        char errorMessage[64];
        char cameraIp[16];
    } data;
};

inline const char* eventToString(EventType type) {
    switch (type) {
        case EventType::NONE:                   return "NONE";
        case EventType::BLE_CLIENT_CONNECTED:   return "BLE_CLIENT_CONNECTED";
        case EventType::BLE_CLIENT_DISCONNECTED:return "BLE_CLIENT_DISCONNECTED";
        case EventType::BLE_AUTH_SUCCESS:       return "BLE_AUTH_SUCCESS";
        case EventType::BLE_AUTH_FAILED:        return "BLE_AUTH_FAILED";
        case EventType::BLE_SESSION_RECEIVED:   return "BLE_SESSION_RECEIVED";
        case EventType::WIFI_CONNECTED:         return "WIFI_CONNECTED";
        case EventType::WIFI_DISCONNECTED:      return "WIFI_DISCONNECTED";
        case EventType::WIFI_FAILED:            return "WIFI_FAILED";
        case EventType::WS_CONNECTED:           return "WS_CONNECTED";
        case EventType::WS_DISCONNECTED:        return "WS_DISCONNECTED";
        case EventType::AUDIO_CHUNK_READY:      return "AUDIO_CHUNK_READY";
        case EventType::CAMERA_DISCOVERED:      return "CAMERA_DISCOVERED";
        case EventType::ERROR_OCCURRED:         return "ERROR_OCCURRED";
        default:                                return "UNKNOWN";
    }
}

#endif
