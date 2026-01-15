#include "app/application.h"
#include "config/audio.h"
#include "audio/ring_buffer.h"
#include "audio/microphone.h"
#include "audio/streamer.h"
#include "ble/provisioning.h"
#include "net/wifi_manager.h"
#include "net/websocket.h"
#include "net/espnow.h"
#include "ui/display.h"

QueueHandle_t Application::eventQueue_ = nullptr;
AppState Application::currentState_ = AppState::BOOT;
SessionConfig Application::sessionConfig_ = {};
char Application::cameraIp_[16] = "";
uint32_t Application::blePasskey_ = 0;

static RingBuffer<AUDIO_RING_BUFFER_SIZE> audioBuffer;

static bool wsSendCallback(const uint8_t* data, size_t len) {
    return WebSocketClient::sendBinary(data, len);
}

static void onBleConnect() {
    AppEvent evt = {EventType::BLE_CLIENT_CONNECTED};
    Application::postEvent(evt);
}

static void onBleDisconnect() {
    AppEvent evt = {EventType::BLE_CLIENT_DISCONNECTED};
    Application::postEvent(evt);
}

static void onBleAuthSuccess() {
    AppEvent evt = {EventType::BLE_AUTH_SUCCESS};
    Application::postEvent(evt);
}

static void onBleAuthFailed() {
    AppEvent evt = {EventType::BLE_AUTH_FAILED};
    Application::postEvent(evt);
}

static void onBleSession(const char* ssid, const char* pass, const char* room, int delay, const char* backendIp) {
    AppEvent evt = {EventType::BLE_SESSION_RECEIVED};
    strncpy(evt.data.session.ssid, ssid, 32);
    strncpy(evt.data.session.password, pass, 64);
    strncpy(evt.data.session.roomId, room, 64);
    strncpy(evt.data.session.backendIp, backendIp, 15);
    evt.data.session.captureDelay = delay;
    Application::postEvent(evt);
}

static void onWifiConnected() {
    AppEvent evt = {EventType::WIFI_CONNECTED};
    Application::postEvent(evt);
}

static void onWifiDisconnected() {
    AppEvent evt = {EventType::WIFI_DISCONNECTED};
    Application::postEvent(evt);
}

static void onWsConnected() {
    AppEvent evt = {EventType::WS_CONNECTED};
    Application::postEvent(evt);
}

static void onWsDisconnected() {
    AppEvent evt = {EventType::WS_DISCONNECTED};
    Application::postEvent(evt);
}

static void onWsText(const char* text) {
    Serial.printf("[APP] WS text: %s\n", text);
}

static void onCameraStatus(const char* ip) {
    AppEvent evt = {EventType::CAMERA_DISCOVERED};
    strncpy(evt.data.cameraIp, ip, 15);
    Application::postEvent(evt);
}

void Application::init() {
    Serial.println("\n####################################");
    Serial.println("### SIC7 MASTER FIRMWARE V2.0 ###");
    Serial.println("####################################\n");

    eventQueue_ = xQueueCreate(16, sizeof(AppEvent));

    Display::init();
    Display::showMessage("BOOTING...");

    WiFiManager::init(onWifiConnected, onWifiDisconnected);
    WebSocketClient::init(onWsConnected, onWsDisconnected, onWsText);

    Microphone::init(&audioBuffer);
    AudioStreamer::init(&audioBuffer, wsSendCallback);

    delay(1000);
    transitionTo(AppState::BLE_ADVERTISING);
}

void Application::run() {
    AppEvent evt;
    while (xQueueReceive(eventQueue_, &evt, pdMS_TO_TICKS(10)) == pdTRUE) {
        handleEvent(evt);
    }

    switch (currentState_) {
        case AppState::BLE_ADVERTISING:
        case AppState::BLE_CONNECTED:
            BLEProvisioning::checkTimeout();
            break;

        case AppState::WIFI_CONNECTING:
            WiFiManager::checkStatus();
            break;

        case AppState::WS_CONNECTING:
        case AppState::STREAMING:
            WebSocketClient::loop();
            break;

        default:
            break;
    }

    static unsigned long lastUiUpdate = 0;
    if (millis() - lastUiUpdate > 200) {
        DisplayData dd;
        dd.state = currentState_;
        dd.passkey = BLEProvisioning::getPasskey();
        dd.authCountdown = BLEProvisioning::isConnected() ? 
            (int)((BLEProvisioning::AUTH_TIMEOUT_MS - (millis() - BLEProvisioning::authStartTime_)) / 1000) : 0;
        dd.myIp = WiFiManager::getIP();
        dd.cameraIp = String(cameraIp_);
        dd.audioLevel = (Microphone::getLastPeak() * 100) / 8000;
        if (dd.audioLevel > 100) dd.audioLevel = 100;
        dd.heartbeat = millis() / 1000;
        Display::update(dd);
        lastUiUpdate = millis();
    }

    static unsigned long lastHeartbeat = 0;
    if (currentState_ == AppState::STREAMING && millis() - lastHeartbeat > 2000) {
        ESPNowProtocol::broadcastSessionStart(
            sessionConfig_.ssid, sessionConfig_.password,
            sessionConfig_.roomId, sessionConfig_.captureDelay,
            sessionConfig_.backendIp);
        lastHeartbeat = millis();
    }
}

void Application::postEvent(const AppEvent& event) {
    if (eventQueue_) {
        xQueueSend(eventQueue_, &event, 0);
    }
}

void Application::handleEvent(const AppEvent& event) {
    Serial.printf("[APP] Event: %s in state %s\n", 
                  eventToString(event.type), stateToString(currentState_));

    switch (event.type) {
        case EventType::BLE_CLIENT_CONNECTED:
            if (currentState_ == AppState::BLE_ADVERTISING) {
                transitionTo(AppState::BLE_CONNECTED);
            }
            break;

        case EventType::BLE_CLIENT_DISCONNECTED:
            if (currentState_ >= AppState::BLE_CONNECTED) {
                transitionTo(AppState::BLE_ADVERTISING);
            }
            break;

        case EventType::BLE_AUTH_SUCCESS:
            if (currentState_ == AppState::BLE_CONNECTED || currentState_ == AppState::BLE_ADVERTISING) {
                transitionTo(AppState::BLE_AUTHENTICATED);
            }
            break;

        case EventType::BLE_SESSION_RECEIVED:
            if (currentState_ == AppState::BLE_AUTHENTICATED || currentState_ == AppState::BLE_ADVERTISING) {
                memcpy(&sessionConfig_, &event.data.session, sizeof(SessionConfig));
                transitionTo(AppState::WIFI_CONNECTING);
            }
            break;

        case EventType::WIFI_CONNECTED:
            if (currentState_ == AppState::WIFI_CONNECTING) {
                transitionTo(AppState::WIFI_CONNECTED);
            }
            break;

        case EventType::WIFI_DISCONNECTED:
            if (currentState_ >= AppState::WIFI_CONNECTED) {
                transitionTo(AppState::WIFI_CONNECTING);
            }
            break;

        case EventType::WS_CONNECTED:
            if (currentState_ == AppState::WS_CONNECTING) {
                transitionTo(AppState::STREAMING);
            }
            break;

        case EventType::WS_DISCONNECTED:
            if (currentState_ == AppState::STREAMING) {
                transitionTo(AppState::WS_CONNECTING);
            }
            break;

        case EventType::CAMERA_DISCOVERED:
            strncpy(cameraIp_, event.data.cameraIp, 15);
            Serial.printf("[APP] Camera discovered: %s\n", cameraIp_);
            break;

        default:
            break;
    }
}

void Application::transitionTo(AppState newState) {
    if (newState == currentState_) return;

    Serial.printf("[APP] Transition: %s -> %s\n", 
                  stateToString(currentState_), stateToString(newState));

    onExitState(currentState_);
    currentState_ = newState;
    onEnterState(newState);
}

void Application::onEnterState(AppState state) {
    switch (state) {
        case AppState::BLE_ADVERTISING:
            // Ensure everything is stopped before starting a new pairing session
            // CRITICAL: Stop data producers FIRST to prevent writing to closed sockets
            Microphone::stop();
            AudioStreamer::stop();
            delay(50); // Give streamer task a moment to finish current loop
            
            WebSocketClient::disconnect();
            delay(100); // Allow WS close frame to be sent
            
            WiFiManager::disconnect(); // STRICT RESET: Drop WiFi to clear LwIP stack
            delay(200); // Give time for LwIP to tear down
            
            BLEProvisioning::init(onBleConnect, onBleDisconnect, 
                                  onBleAuthSuccess, onBleAuthFailed, onBleSession);
            break;

        case AppState::WIFI_CONNECTING:
            // Don't deinit BLE yet, wait for IP assignment to notify frontend
            delay(200);
            WiFiManager::connect(sessionConfig_.ssid, sessionConfig_.password);
            break;

        case AppState::WIFI_CONNECTED:
            {
                String ip = WiFiManager::getIP();
                Serial.printf("[APP] Sending Status IP: %s\n", ip.c_str());
                BLEProvisioning::sendStatus(ip.c_str());
                // Give time for notification to propagate
                delay(100);
                
                // BLEProvisioning::deinit(); // DO NOT deinit BLE as per user request
                
                WiFiManager::enableHighPerformance();
                ESPNowProtocol::init(onCameraStatus);
                transitionTo(AppState::WS_CONNECTING);
            }
            break;

        case AppState::WS_CONNECTING:
            WebSocketClient::connect(sessionConfig_.backendIp, 3000, sessionConfig_.roomId, false);
            break;

        case AppState::STREAMING:
            AudioStreamer::resetSession();
            Microphone::start();
            AudioStreamer::start();
            ESPNowProtocol::broadcastSessionStart(
                sessionConfig_.ssid, sessionConfig_.password,
                sessionConfig_.roomId, sessionConfig_.captureDelay,
                sessionConfig_.backendIp);
            break;

        default:
            break;
    }
}

void Application::onExitState(AppState state) {
    switch (state) {
        case AppState::STREAMING:
            // Minor cleanup, but primary cleanup is in BLE_ADVERTISING entry
            Microphone::stop();
            AudioStreamer::stop();
            break;

        default:
            break;
    }
}

AppState Application::getState() {
    return currentState_;
}

const SessionConfig& Application::getSessionConfig() {
    return sessionConfig_;
}

const char* Application::getCameraIp() {
    return cameraIp_;
}
