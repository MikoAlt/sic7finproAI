#ifndef TEST_HELPERS_H
#define TEST_HELPERS_H

#include <Arduino.h>
#include "config/protocol.h"

// Helper to manually parse a comma-separated payload for testing
struct SessionConfig {
    String ssid;
    String pass;
    String room;
    int delay;
};

SessionConfig parseSessionPayload(const char* payload) {
    String raw = String(payload);
    int c1 = raw.indexOf(',');
    int c2 = raw.indexOf(',', c1 + 1);
    int c3 = raw.indexOf(',', c2 + 1);
    
    SessionConfig cfg;
    if (c1 != -1 && c2 != -1 && c3 != -1) {
        cfg.ssid = raw.substring(0, c1);
        cfg.pass = raw.substring(c1 + 1, c2);
        cfg.room = raw.substring(c2 + 1, c3);
        cfg.delay = raw.substring(c3 + 1).toInt();
    }
    return cfg;
}

#endif
