#ifndef WEBSOCKET_CLIENT_H
#define WEBSOCKET_CLIENT_H

#include <Arduino.h>
#include <WebSocketsClient.h>

class WebSocketClient {
public:
    using EventCallback = void(*)(void);
    using TextCallback = void(*)(const char* text);

    static void init(EventCallback onConnected, EventCallback onDisconnected, TextCallback onText);
    static void connect(const char* host, int port, const char* roomId, bool ssl = false);
    static void disconnect();
    static bool isConnected();
    static bool isReady();
    static bool sendBinary(const uint8_t* data, size_t len);
    static void sendText(const char* text);
    static void loop();

private:
    static void onEvent(WStype_t type, uint8_t* payload, size_t length);

    static WebSocketsClient ws_;
    static String roomId_;
    static bool handshakeSent_;
    static EventCallback onConnected_;
    static EventCallback onDisconnected_;
    static TextCallback onText_;
};

#endif
