#include "net/websocket.h"

WebSocketsClient WebSocketClient::ws_;
String WebSocketClient::roomId_ = "";
bool WebSocketClient::handshakeSent_ = false;
WebSocketClient::EventCallback WebSocketClient::onConnected_ = nullptr;
WebSocketClient::EventCallback WebSocketClient::onDisconnected_ = nullptr;
WebSocketClient::TextCallback WebSocketClient::onText_ = nullptr;

void WebSocketClient::init(EventCallback onConnected, EventCallback onDisconnected, TextCallback onText) {
    onConnected_ = onConnected;
    onDisconnected_ = onDisconnected;
    onText_ = onText;
    Serial.println("[WS] Client initialized");
}

void WebSocketClient::onEvent(WStype_t type, uint8_t* payload, size_t length) {
    switch (type) {
        case WStype_CONNECTED:
            Serial.printf("[WS] Connected: %s\n", payload);
            break;
        case WStype_DISCONNECTED:
            Serial.println("[WS] Disconnected");
            handshakeSent_ = false;
            if (onDisconnected_) onDisconnected_();
            break;
        case WStype_TEXT:
            Serial.printf("[WS] Text: %s\n", payload);
            if (onText_) onText_((const char*)payload);
            break;
        case WStype_ERROR:
            Serial.printf("[WS] Error: %s\n", payload);
            break;
        default:
            break;
    }
}

void WebSocketClient::connect(const char* host, int port, const char* roomId, bool ssl) {
    roomId_ = String(roomId);
    handshakeSent_ = false;

    Serial.printf("[WS] Connecting to %s://%s:%d\n", ssl ? "wss" : "ws", host, port);

    if (ssl) {
        ws_.beginSSL(host, port, "/ws/audio");
    } else {
        ws_.begin(host, port, "/ws/audio");
    }

    ws_.onEvent(onEvent);
    ws_.setReconnectInterval(5000);
}

void WebSocketClient::disconnect() {
    ws_.disconnect();
    handshakeSent_ = false;
}

bool WebSocketClient::isConnected() {
    return ws_.isConnected();
}

bool WebSocketClient::isReady() {
    return ws_.isConnected() && handshakeSent_;
}

bool WebSocketClient::sendBinary(const uint8_t* data, size_t len) {
    if (isReady()) {
        return ws_.sendBIN(data, len);
    }
    return false;
}

void WebSocketClient::sendText(const char* text) {
    if (ws_.isConnected()) {
        ws_.sendTXT(text);
    }
}

void WebSocketClient::loop() {
    ws_.loop();

    if (ws_.isConnected() && !handshakeSent_) {
        String msg = "{\"type\":\"join-room\",\"roomId\":\"" + roomId_ + "\"}";
        ws_.sendTXT(msg);
        handshakeSent_ = true;
        Serial.println("[WS] Join room sent");
        if (onConnected_) onConnected_();
    }
}
