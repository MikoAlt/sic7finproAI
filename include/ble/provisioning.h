#ifndef BLE_PROVISIONING_H
#define BLE_PROVISIONING_H

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include "config/pins.h"

class BLEProvisioning {
public:
    using EventCallback = void(*)(void);
    using SessionCallback = void(*)(const char* ssid, const char* pass, 
                                     const char* room, int delay, const char* backendIp);

    static void init(EventCallback onConnect, EventCallback onDisconnect,
                     EventCallback onAuthSuccess, EventCallback onAuthFailed,
                     SessionCallback onSession);
    static void deinit();
    static bool isConnected();
    static bool isAuthenticated();
    static uint32_t getPasskey();
    static void checkTimeout();
    static void sendStatus(const char* status);

    static unsigned long authStartTime_;
    static const unsigned long AUTH_TIMEOUT_MS = 30000;

private:
    static void regeneratePasskey();

    static uint32_t passkey_;
    static bool connected_;
    static bool authenticated_;

    static EventCallback onConnect_;
    static EventCallback onDisconnect_;
    static EventCallback onAuthSuccess_;
    static EventCallback onAuthFailed_;
    static SessionCallback onSession_;

    friend class BLEServerCB;
    friend class AuthCharCB;
    friend class SessionCharCB;
};

#endif
