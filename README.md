# ESP32-Mic Master (Mic + BLE + OLED)

This device acts as the session master, coordinating the room lifecycle and capturing high-quality audio.

## 🤖 LLM/Agent Guide
- **Hardware**: ESP32, I2S Microphone, SSD1306 OLED via I2C.
- **PlatformIO**: Standard project structure. Source in `src/`, headers in `include/`.
- **Session Lifecycle**:
    1. **BLE**: Pairs with user (Passkey security).
    2. **ESP-NOW**: Provisions Slaves with WiFi/Room credentials.
    3. **WebRTC**: Streams Opus-encoded audio to backend for real-time transcription.
- **Code Standards**:
    - Modular Handlers: `ble_handler.cpp`, `i2s_handler.cpp`, etc.
    - Protocol V3: Packet types defined in `include/config/protocol.h`.

## Key Files
- `src/main.cpp`: State machine for session start/stop.
- `include/handlers/rtc_handler.h`: WebRTC peer connection logic.
