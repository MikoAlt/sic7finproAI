#ifndef APPLICATION_H
#define APPLICATION_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "app/state.h"
#include "app/events.h"

class Application {
public:
    static void init();
    static void run();
    static void postEvent(const AppEvent& event);
    static AppState getState();
    static const SessionConfig& getSessionConfig();
    static const char* getCameraIp();

private:
    static void handleEvent(const AppEvent& event);
    static void transitionTo(AppState newState);
    static void onEnterState(AppState state);
    static void onExitState(AppState state);
    static void switchEspNowToWifi();
    static void switchWifiToEspNow();

    static QueueHandle_t eventQueue_;
    static AppState currentState_;
    static SessionConfig sessionConfig_;
    static char cameraIp_[16];
    static uint32_t blePasskey_;
    static bool sessionActive_;
};

#endif
