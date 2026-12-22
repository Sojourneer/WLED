#include "wled.h"

/*
  This usermod reads serial data from a fused camera/mmwave/etc sensor
  and stores the data in public members, where other usermods can read them.
*/

class SerialPositionSensor : public Usermod {
  public:
    // Extensible state variables
    uint8_t currentPoseIdx = 27;
    uint8_t trackedR = 40, trackedG = 180, trackedB = 255;
    bool visitorActive = false;
    unsigned long lastMsgMs = 0;

  private:
    static constexpr int CAM_RX_PIN = 34; // Input-only pin wired to Camera TX
    static constexpr int CAM_TX_PIN = 26; // Safe remapped TX pin
    static constexpr size_t RX_BUF_SIZE = 192;

    char rxBuf[RX_BUF_SIZE];
    size_t rxPos = 0;


    void parseJsonLine(const char* line) {
      DEBUG_PRINT("Parsing JSON line:");
      DEBUG_PRINTLN(line);
      StaticJsonDocument<192> doc;
      DeserializationError err = deserializeJson(doc, line);
      if (err) return; // Ignore malformed/partial lines

      lastMsgMs = millis();

      if (doc.containsKey("active")) {
        visitorActive = doc["active"].as<int>() != 0;
      }
      if (doc.containsKey("pose")) {
        uint8_t p = doc["pose"].as<uint8_t>();
        if (p < 64) currentPoseIdx = p;
      }
      if (doc.containsKey("rgb") && doc["rgb"].is<JsonArray>()) {
        JsonArray rgb = doc["rgb"].as<JsonArray>();
        if (rgb.size() >= 3) {
          trackedR = rgb[0].as<uint8_t>();
          trackedG = rgb[1].as<uint8_t>();
          trackedB = rgb[2].as<uint8_t>();
        }
      }
      // Future fields (e.g., doc["expr"], doc["blink"]) can be added right here
      // Then you also need to add the corresponding state variables as public members above
    }

  public:
    void setup() override {
      // Remap UART1 away from SPI flash pins (9/10) to GPIO 34 (RX) and GPIO 26 (TX)
      Serial1.begin(115200, SERIAL_8N1, CAM_RX_PIN, CAM_TX_PIN);
      //Serial1.setRxBufferSize(512);
    }

    void loop() override {
      while (Serial1.available() > 0) {
        char c = (char)Serial1.read();
        if (c == '\n') {
          rxBuf[rxPos] = '\0';
          if (rxPos > 0) {
            parseJsonLine(rxBuf);
          }
          rxPos = 0;
        } else if (c != '\r') {
          if (rxPos < RX_BUF_SIZE - 1) {
            rxBuf[rxPos++] = c;
          } else {
            // Buffer overflow guard: reset and wait for next newline
            rxPos = 0;
          }
        }
      }

      // Auto-fallback to idle if camera stream pauses for > 2 seconds
      if (visitorActive && (millis() - lastMsgMs > 2000)) {
        visitorActive = false;
      }
    }

    uint16_t getId() override {
      return USERMOD_ID_SERIAL_POSITION_SENSOR; // Replace with your custom usermod ID
    }
};

static SerialPositionSensor serial_position_sensor_usermod;
REGISTER_USERMOD(serial_position_sensor_usermod);
