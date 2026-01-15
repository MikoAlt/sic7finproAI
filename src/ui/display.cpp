#include "ui/display.h"

static Adafruit_SSD1306 oled(128, 64, &Wire, -1);
SemaphoreHandle_t Display::mutex_ = nullptr;

bool Display::init() {
    if (mutex_ == nullptr) {
        mutex_ = xSemaphoreCreateMutex();
    }

    xSemaphoreTake(mutex_, portMAX_DELAY);

    Wire.begin(OLED_SDA, OLED_SCL);
    Wire.setClock(400000);

    if (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
        Serial.println("[DISPLAY] SSD1306 init failed");
        xSemaphoreGive(mutex_);
        return false;
    }

    oled.clearDisplay();
    oled.setTextColor(WHITE);
    oled.setTextSize(1);
    oled.setCursor(0, 0);
    oled.println("SIC7 Master");
    oled.display();

    xSemaphoreGive(mutex_);
    Serial.println("[DISPLAY] Initialized");
    return true;
}

void Display::update(const DisplayData& d) {
    if (mutex_ == nullptr || xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) != pdTRUE) return;

    oled.clearDisplay();
    oled.setCursor(0, 0);
    oled.setTextSize(1);

    switch (d.state) {
        case AppState::STREAMING:
            oled.println("SESSION ACTIVE");
            oled.print("M:");
            oled.println(d.myIp);
            oled.print("C:");
            oled.println(d.cameraIp.length() > 0 ? d.cameraIp : "Connecting...");

            oled.setCursor(110, 0);
            oled.print(d.heartbeat % 10);

            {
                int barWidth = (d.audioLevel * 128) / 100;
                if (barWidth > 128) barWidth = 128;
                oled.drawRect(0, 50, 128, 10, WHITE);
                oled.fillRect(0, 50, barWidth, 10, WHITE);
            }
            break;

        case AppState::WIFI_CONNECTING:
        case AppState::WIFI_CONNECTED:
        case AppState::WS_CONNECTING:
            oled.println("CONNECTING...");
            oled.print("State: ");
            oled.println(stateToString(d.state));
            break;

        case AppState::BLE_AUTHENTICATED:
            oled.println("AUTHENTICATED");
            oled.println("Connecting WiFi...");
            break;

        case AppState::BLE_CONNECTED:
            oled.println("ENTER PIN IN APP");
            oled.printf("Timeout: %ds\n", d.authCountdown);
            oled.setCursor(0, 30);
            oled.setTextSize(2);
            oled.printf("%06u", d.passkey);
            break;

        case AppState::BLE_ADVERTISING:
        default:
            oled.println("WAITING FOR");
            oled.println("CONNECTION");
            oled.setCursor(0, 30);
            oled.setTextSize(2);
            oled.printf("%06u", d.passkey);
            oled.setTextSize(1);
            oled.setCursor(0, 56);
            oled.println("PIN");
            break;
    }

    oled.display();
    xSemaphoreGive(mutex_);
}

void Display::showMessage(const char* msg, int textSize) {
    if (mutex_ == nullptr || xSemaphoreTake(mutex_, pdMS_TO_TICKS(100)) != pdTRUE) return;

    oled.clearDisplay();
    oled.setCursor(0, 0);
    oled.setTextSize(textSize);
    oled.println(msg);
    oled.display();

    xSemaphoreGive(mutex_);
}
