#ifndef APP_STATE_H
#define APP_STATE_H

enum class AppState {
    BOOT,
    BLE_ADVERTISING,
    BLE_CONNECTED,
    BLE_AUTHENTICATED,
    WIFI_CONNECTING,
    WIFI_CONNECTED,
    WS_CONNECTING,
    STREAMING,
    ERROR
};

inline const char* stateToString(AppState state) {
    switch (state) {
        case AppState::BOOT:             return "BOOT";
        case AppState::BLE_ADVERTISING:  return "BLE_ADVERTISING";
        case AppState::BLE_CONNECTED:    return "BLE_CONNECTED";
        case AppState::BLE_AUTHENTICATED:return "BLE_AUTHENTICATED";
        case AppState::WIFI_CONNECTING:  return "WIFI_CONNECTING";
        case AppState::WIFI_CONNECTED:   return "WIFI_CONNECTED";
        case AppState::WS_CONNECTING:    return "WS_CONNECTING";
        case AppState::STREAMING:        return "STREAMING";
        case AppState::ERROR:            return "ERROR";
        default:                         return "UNKNOWN";
    }
}

#endif
