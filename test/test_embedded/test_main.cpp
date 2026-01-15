#include <unity.h>
#include <Arduino.h>
#include "config/protocol.h"
#include "test_helpers.h"

void test_packet_start_session_construction() {
    struct_message tx;
    tx.type = PKT_SESSION_START;
    String ssid = "TestWiFi";
    String pass = "TestPass";
    String room = "Room123";
    int delay = 5000;
    
    snprintf(tx.payload, sizeof(tx.payload), "%s,%s,%s,%d", ssid.c_str(), pass.c_str(), room.c_str(), delay);
    
    SessionConfig cfg = parseSessionPayload(tx.payload);
    
    TEST_ASSERT_EQUAL_STRING(ssid.c_str(), cfg.ssid.c_str());
    TEST_ASSERT_EQUAL_STRING(pass.c_str(), cfg.pass.c_str());
    TEST_ASSERT_EQUAL_STRING(room.c_str(), cfg.room.c_str());
    TEST_ASSERT_EQUAL(delay, cfg.delay);
}

void test_packet_stop_session_construction() {
    struct_message tx;
    tx.type = PKT_SESSION_STOP;
    strcpy(tx.payload, "EVICT");
    
    TEST_ASSERT_EQUAL(PKT_SESSION_STOP, tx.type);
    TEST_ASSERT_EQUAL_STRING("EVICT", tx.payload);
}

void test_parsing_invalid_payloads() {
    // Missing commas
    SessionConfig cfg1 = parseSessionPayload("SSID,PASS");
    TEST_ASSERT_EQUAL_STRING("", cfg1.ssid.c_str());
    
    // Empty values
    SessionConfig cfg2 = parseSessionPayload(",,,");
    TEST_ASSERT_EQUAL_STRING("", cfg2.ssid.c_str());
    TEST_ASSERT_EQUAL_STRING("", cfg2.pass.c_str());
    TEST_ASSERT_EQUAL_STRING("", cfg2.room.c_str());
    TEST_ASSERT_EQUAL(0, cfg2.delay);
}

void test_packet_status_construction() {
    struct_message tx;
    tx.type = PKT_STATUS;
    String ip = "192.168.1.100";
    strncpy(tx.payload, ip.c_str(), sizeof(tx.payload));
    
    TEST_ASSERT_EQUAL(PKT_STATUS, tx.type);
    TEST_ASSERT_EQUAL_STRING(ip.c_str(), tx.payload);
}

void setup() {
    delay(2000); // Wait for board to stabilize
    UNITY_BEGIN();
    RUN_TEST(test_packet_start_session_construction);
    RUN_TEST(test_packet_stop_session_construction);
    RUN_TEST(test_parsing_invalid_payloads);
    RUN_TEST(test_packet_status_construction);
    UNITY_END();
}

void loop() {
    // Nothing to do in loop
}
