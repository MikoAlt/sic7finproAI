#include "ble/provisioning.h"
#include <vector>

#define SERVICE_UUID        "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CHAR_AUTH_UUID      "a1b2c3d4-1234-5678-9abc-def012345678"
#define CHAR_SESSION_UUID   "beb5483e-36e1-4688-b7f5-ea07361b26a8"
#define CHAR_STATUS_UUID    "1905658e-d90c-4ec8-b68c-4a347209a32c"

uint32_t BLEProvisioning::passkey_ = 0;
bool BLEProvisioning::connected_ = false;
bool BLEProvisioning::authenticated_ = false;
unsigned long BLEProvisioning::authStartTime_ = 0;

BLEProvisioning::EventCallback BLEProvisioning::onConnect_ = nullptr;
BLEProvisioning::EventCallback BLEProvisioning::onDisconnect_ = nullptr;
BLEProvisioning::EventCallback BLEProvisioning::onAuthSuccess_ = nullptr;
BLEProvisioning::EventCallback BLEProvisioning::onAuthFailed_ = nullptr;
BLEProvisioning::SessionCallback BLEProvisioning::onSession_ = nullptr;

static NimBLEServer* pServer = nullptr;
static NimBLECharacteristic* pStatusChar = nullptr;

class BLEServerCB : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* server) override {
        BLEProvisioning::connected_ = true;
        BLEProvisioning::authenticated_ = false;
        BLEProvisioning::authStartTime_ = millis();
        Serial.println("[BLE] Client connected");
        if (BLEProvisioning::onConnect_) BLEProvisioning::onConnect_();
    }

    void onDisconnect(NimBLEServer* server) override {
        bool wasAuth = BLEProvisioning::authenticated_;
        BLEProvisioning::connected_ = false;
        BLEProvisioning::authenticated_ = false;
        BLEProvisioning::authStartTime_ = 0;
        Serial.println("[BLE] Client disconnected");
        if (BLEProvisioning::onDisconnect_) BLEProvisioning::onDisconnect_();
        BLEProvisioning::regeneratePasskey();
        NimBLEDevice::getAdvertising()->start();
    }
};

class AuthCharCB : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pChar) override {
        if (BLEProvisioning::authenticated_) return;

        std::string val = pChar->getValue();
        if (val.length() > 0) {
            uint32_t input = atoi(val.c_str());
            Serial.printf("[BLE] Auth attempt: %u\n", input);

            if (input == BLEProvisioning::passkey_) {
                BLEProvisioning::authenticated_ = true;
                Serial.println("[BLE] Auth SUCCESS");
                if (BLEProvisioning::onAuthSuccess_) BLEProvisioning::onAuthSuccess_();
            } else {
                Serial.println("[BLE] Auth FAILED");
                if (BLEProvisioning::onAuthFailed_) BLEProvisioning::onAuthFailed_();
                if (pServer && BLEProvisioning::connected_) {
                    std::vector<uint16_t> peers = pServer->getPeerDevices();
                    for (auto id : peers) {
                        pServer->disconnect(id);
                    }
                }
            }
        }
    }
};

class SessionCharCB : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pChar) override {
        if (!BLEProvisioning::authenticated_) {
            Serial.println("[BLE] Session rejected - not authenticated");
            return;
        }

        std::string val = pChar->getValue();
        if (val.length() > 0 && BLEProvisioning::onSession_) {
            String raw = String(val.c_str());
            int c1 = raw.indexOf(',');
            int c2 = raw.indexOf(',', c1 + 1);
            int c3 = raw.indexOf(',', c2 + 1);
            int c4 = raw.indexOf(',', c3 + 1);

            if (c1 != -1 && c2 != -1 && c3 != -1 && c4 != -1) {
                String ssid = raw.substring(0, c1);
                String pass = raw.substring(c1 + 1, c2);
                String room = raw.substring(c2 + 1, c3);
                int delay = raw.substring(c3 + 1, c4).toInt();
                String backendIp = raw.substring(c4 + 1);

                Serial.printf("[BLE] Session: %s / %s / %s / %d / %s\n",
                              ssid.c_str(), room.c_str(), backendIp.c_str(), delay, "***");
                BLEProvisioning::onSession_(ssid.c_str(), pass.c_str(), room.c_str(), 
                                            delay, backendIp.c_str());
            }
        }
    }
};

void BLEProvisioning::init(EventCallback onConnect, EventCallback onDisconnect,
                           EventCallback onAuthSuccess, EventCallback onAuthFailed,
                           SessionCallback onSession) {
    onConnect_ = onConnect;
    onDisconnect_ = onDisconnect;
    onAuthSuccess_ = onAuthSuccess;
    onAuthFailed_ = onAuthFailed;
    onSession_ = onSession;

    // Reset internal state
    connected_ = false;
    authenticated_ = false;
    authStartTime_ = 0;

    // If already initialized, just ensure we are advertising and have a new passkey
    if (pServer != nullptr) {
        Serial.println("[BLE] Already initialized, resetting state...");
        
        // If we are connected, force disconnect? 
        // No, let the state machine handle that. 
        // But if we are called here, we assume we want to be in advertising mode.
        
        regeneratePasskey(); // Ensure we have a fresh key
        NimBLEDevice::getAdvertising()->start();
        return;
    }

    regeneratePasskey();

    NimBLEDevice::init(DEVICE_NAME);
    pServer = NimBLEDevice::createServer();
    pServer->setCallbacks(new BLEServerCB());

    NimBLEService* pService = pServer->createService(SERVICE_UUID);

    NimBLECharacteristic* pAuth = pService->createCharacteristic(
        CHAR_AUTH_UUID, NIMBLE_PROPERTY::WRITE);
    pAuth->setCallbacks(new AuthCharCB());

    NimBLECharacteristic* pSess = pService->createCharacteristic(
        CHAR_SESSION_UUID, NIMBLE_PROPERTY::WRITE);
    pSess->setCallbacks(new SessionCharCB());

    NimBLECharacteristic* pStatus = pService->createCharacteristic(
        CHAR_STATUS_UUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    // NimBLE automatically adds the 2902 descriptor if notify is enabled
    pStatusChar = pStatus;

    pService->start();

    NimBLEAdvertising* pAdv = NimBLEDevice::getAdvertising();
    pAdv->addServiceUUID(SERVICE_UUID);
    pAdv->setScanResponse(true);
    pAdv->start();

    Serial.println("[BLE] Initialized and advertising");
}

void BLEProvisioning::deinit() {
    Serial.println("[BLE] Deinitializing");
    NimBLEDevice::deinit(true);
    pServer = nullptr;
}

void BLEProvisioning::regeneratePasskey() {
    passkey_ = random(100000, 999999);
    Serial.printf("[BLE] New passkey: %06u\n", passkey_);
}

void BLEProvisioning::checkTimeout() {
    if (connected_ && !authenticated_ && authStartTime_ > 0) {
        if (millis() - authStartTime_ > AUTH_TIMEOUT_MS) {
            Serial.println("[BLE] Auth timeout");
            if (pServer) {
                std::vector<uint16_t> peers = pServer->getPeerDevices();
                for (auto id : peers) {
                    pServer->disconnect(id);
                }
            }
        }
    }
}

bool BLEProvisioning::isConnected() { return connected_; }
bool BLEProvisioning::isAuthenticated() { return authenticated_; }
uint32_t BLEProvisioning::getPasskey() { return passkey_; }

void BLEProvisioning::sendStatus(const char* status) {
    if (pStatusChar) {
        pStatusChar->setValue((std::string)status);
        pStatusChar->notify();
        Serial.printf("[BLE] Status notified: %s\n", status);
    }
}
