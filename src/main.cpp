#include <Arduino.h>
#include <WiFi.h>
#include "app/application.h"
#include "app/events.h"

void setup() {
    Serial.begin(115200);
    delay(1000);
    // Remove aggressive WiFi disconnect to preventing radio state issues
    // WiFi.disconnect(true, true);
    
    Application::init();
}

void loop() {
    Application::run();
    
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();
        
        if (cmd == "REBOOT") {
            ESP.restart();
        } else if (cmd == "STATE") {
            Serial.printf("[DEBUG] Current state: %s\n", stateToString(Application::getState()));
        } else if (cmd.startsWith("TEST ")) {
            String params = cmd.substring(5);
            int c1 = params.indexOf(',');
            int c2 = params.indexOf(',', c1 + 1);
            int c3 = params.indexOf(',', c2 + 1);
            
            if (c1 != -1 && c2 != -1 && c3 != -1) {
                String ssid = params.substring(0, c1);
                String pass = params.substring(c1 + 1, c2);
                String room = params.substring(c2 + 1, c3);
                String backendIp = params.substring(c3 + 1);
                
                Serial.println("[TEST] Injecting session config via serial...");
                Serial.printf("[TEST] SSID: %s, Room: %s, Backend: %s\n", 
                              ssid.c_str(), room.c_str(), backendIp.c_str());
                
                AppEvent evt = {EventType::BLE_SESSION_RECEIVED};
                strncpy(evt.data.session.ssid, ssid.c_str(), 32);
                strncpy(evt.data.session.password, pass.c_str(), 64);
                strncpy(evt.data.session.roomId, room.c_str(), 64);
                strncpy(evt.data.session.backendIp, backendIp.c_str(), 15);
                evt.data.session.captureDelay = 5000;
                
                AppEvent authEvt = {EventType::BLE_AUTH_SUCCESS};
                Application::postEvent(authEvt);
                delay(100);
                Application::postEvent(evt);
                
                Serial.println("[TEST] Session injected. Transitioning...");
            } else {
                Serial.println("[TEST] Usage: TEST ssid,password,room,backendIp");
            }
        }
    }
}