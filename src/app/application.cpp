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
bool Application::sessionActive_ = false;

static RingBuffer<AUDIO_RING_BUFFER_SIZE>* audioBuffer = nullptr;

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

    // Allocate Audio Buffer (Heap)
    audioBuffer = new RingBuffer<AUDIO_RING_BUFFER_SIZE>();
    if (!audioBuffer) {
        Serial.println("[CRITICAL] Audio Buffer Allocation Failed!");
        Display::showMessage("RAM ERROR");
        while(1) delay(100);
    }

    Microphone::init(audioBuffer);
    AudioStreamer::init(audioBuffer, wsSendCallback);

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

    // No heartbeat in loop. ESP-NOW is disabled in STREAMING state.
    
    // Periodic Relief (STOP) Broadcast in Idle State
    // "Beats" every 5 seconds to ensure any zombie cameras are evicted
    static unsigned long lastRelief = 0;
    if (currentState_ == AppState::BLE_ADVERTISING && millis() - lastRelief > 5000) {
        Serial.println("[APP] Sending Periodic Relief...");
        ESPNowProtocol::broadcastSessionStop(); 
        lastRelief = millis();
    }
}

void Application::postEvent(const AppEvent& event) {
    if (eventQueue_) {
        xQueueSend(eventQueue_, &event, 0);
    }
}

#include <esp_wifi.h> // For promiscuous hack

void Application::switchEspNowToWifi() {
    Serial.println("[APP] Soft Switch: ESP-NOW -> WiFi");

    // 1. De-init ESP-NOW Protocol explicitly
    if (esp_now_deinit() != ESP_OK) {
        Serial.println("[ERROR] ESP-NOW deinit failed");
    }

    // 2. Set WiFi to Station Mode (Critical for BLE)
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(true); // REQUIRED for BLE Coexistence (allocates radio time)

    // 3. Connect to AP
    WiFi.begin(sessionConfig_.ssid, sessionConfig_.password);
}

void Application::switchWifiToEspNow() {
    Serial.println("[APP] Switching Back: WiFi -> ESP-NOW");

    // 0. Ensure WiFi is ON (Crucial for first boot / ESP-NOW)
    WiFi.mode(WIFI_STA);
    
    // 1. Disconnect WiFi (False = Keep Radio ON for BLE)
    WiFi.disconnect(false);
    delay(100);

    // 2. Clear previous ESP-NOW state (Fixes "Exist" error in Init)
    esp_now_deinit();

    // 3. Re-Init & Add Broadcast Peer via Protocol Class
    // This handles esp_now_init() inside
    if (!ESPNowProtocol::init(nullptr)) {
        Serial.println("[ERROR] ESP-NOW init failed in switch");
        return;
    }

    // 4. Force Channel Switch (Promiscuous Mode Hack)
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
    esp_wifi_set_promiscuous(false);
    
    Serial.println("[APP] Switch Back Complete");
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
            // Only go back to advertising if we are NOT yet on WiFi
            if (currentState_ == AppState::BLE_CONNECTED || currentState_ == AppState::BLE_AUTHENTICATED) {
                transitionTo(AppState::BLE_ADVERTISING);
            } else {
                Serial.println("[APP] BLE disconnected (Ignored - WiFi Active)");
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
                sessionActive_ = true; // Mark session as active
                
                // 1. Init ESP-NOW for handshake
                ESPNowProtocol::init(nullptr);
                
                // 2. Broadcast Session Start (Reliable)
                if (ESPNowProtocol::broadcastSessionStart(
                        sessionConfig_.ssid, sessionConfig_.password,
                        sessionConfig_.roomId, sessionConfig_.captureDelay,
                        sessionConfig_.backendIp)) {
                    Serial.println("[APP] Session Handshake OK");
                } else {
                    Serial.println("[APP] Session Handshake FAILED (No ACK)");
                    // Continue anyway? Or fail? User didn't specify error path.
                    // Assuming proceed to WiFi as fallback.
                }

                // 3. Soft Switch to WiFi
                switchEspNowToWifi();
                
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
            
            WiFiManager::disconnect(); 
            
            // Radio State: Ensure we are in STA mode and on ESP-NOW channel
            switchWifiToEspNow(); 

            // TEARDOWN HANDSHAKE: Only if we had an active session
            if (sessionActive_) {
                ESPNowProtocol::broadcastSessionStop(); // Reliable STOP
                sessionActive_ = false; // Reset flag
            }
            
            BLEProvisioning::init(onBleConnect, onBleDisconnect, 
                                  onBleAuthSuccess, onBleAuthFailed, onBleSession);
            break;

        case AppState::WIFI_CONNECTING:
            // WiFi.begin already called in switchEspNowToWifi
            // Just wait for connection event
            break;

        case AppState::WIFI_CONNECTED:
            {
                String ip = WiFiManager::getIP();
                Serial.printf("[APP] Sending Status IP: %s\n", ip.c_str());
                BLEProvisioning::sendStatus(ip.c_str());
                // Give time for notification to propagate
                delay(100);
                
                WiFiManager::enableHighPerformance();
                // ESPNowProtocol::init(onCameraStatus); // REMOVED: Soft Switch disables ESP-NOW here.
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
            // REMOVED: Heartbeat broadcast via ESP-NOW. We use WiFi only now.
            // ESPNowProtocol::broadcastSessionStart(...) 
            break;

        default:
            break;
    }
}

void Application::onExitState(AppState state) {
    switch (state) {
        case AppState::STREAMING:
            // Minor cleanup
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
