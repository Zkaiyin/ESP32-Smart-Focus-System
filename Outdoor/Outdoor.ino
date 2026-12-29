#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_arduino_version.h>

const int RED_LED = 5;
const int GREEN_LED = 6;

const int WIFI_CHANNEL = 1;

const unsigned long TIMEOUT = 3000;

struct StatePacket {
  uint8_t mode;
};

portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

uint8_t receivedMode = 0;

unsigned long lastReceived = 0;

bool hasReceived = false;

int previousMode = -1;

// ==================== Receive Callback ====================

#if ESP_ARDUINO_VERSION_MAJOR >= 3

void onReceive(
  const esp_now_recv_info_t* info,
  const uint8_t* data,
  int len
) {

#else

void onReceive(
  const uint8_t* mac,
  const uint8_t* data,
  int len
) {

#endif

  if (len != sizeof(StatePacket)) {
    return;
  }

  StatePacket packet;

  memcpy(&packet, data, sizeof(packet));

  if (packet.mode > 2) {
    return;
  }

  unsigned long now = millis();

  portENTER_CRITICAL(&mux);

  receivedMode = packet.mode;
  lastReceived = now;
  hasReceived = true;

  portEXIT_CRITICAL(&mux);
}

// ==================== Setup ====================

void setup() {

  Serial.begin(115200);

  pinMode(RED_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);

  digitalWrite(RED_LED, LOW);
  digitalWrite(GREEN_LED, LOW);

  WiFi.mode(WIFI_STA);

  if (
    esp_wifi_set_channel(
      WIFI_CHANNEL,
      WIFI_SECOND_CHAN_NONE
    ) != ESP_OK
  ) {

    Serial.println("Channel setup failed");

    return;
  }

  Serial.println("ESP32 Door Indicator V5");

  Serial.print("MAC Address: ");
  Serial.println(WiFi.macAddress());

  if (esp_now_init() != ESP_OK) {

    Serial.println("ESP-NOW init failed");

    return;
  }

  if (
    esp_now_register_recv_cb(onReceive)
    != ESP_OK
  ) {

    Serial.println("Callback setup failed");

    return;
  }

  Serial.println("ESP-NOW receiver ready");

  Serial.println("Waiting for main ESP32...");
}

// ==================== Main Loop ====================

void loop() {

  uint8_t currentMode;

  unsigned long receivedTime;

  bool received;

  portENTER_CRITICAL(&mux);

  currentMode = receivedMode;

  receivedTime = lastReceived;

  received = hasReceived;

  portEXIT_CRITICAL(&mux);

  unsigned long now = millis();

  // Connection timeout

  if (
    !received ||
    now - receivedTime >= TIMEOUT
  ) {

    bool blink = (now / 500) % 2 == 0;

    digitalWrite(
      RED_LED,
      blink ? HIGH : LOW
    );

    digitalWrite(
      GREEN_LED,
      blink ? HIGH : LOW
    );

    if (previousMode != -2) {

      Serial.println(
        "Waiting for main ESP32..."
      );

      previousMode = -2;
    }

  } else {

    // IDLE = 0
    // FOCUS = 1
    // REST = 2

    digitalWrite(
      RED_LED,
      currentMode == 1 ? HIGH : LOW
    );

    digitalWrite(
      GREEN_LED,
      currentMode == 2 ? HIGH : LOW
    );

    if (currentMode != previousMode) {

      if (currentMode == 0) {

        Serial.println("IDLE - ALL OFF");

      } else if (currentMode == 1) {

        Serial.println("FOCUS - RED ON");

      } else if (currentMode == 2) {

        Serial.println("REST - GREEN ON");
      }

      previousMode = currentMode;
    }
  }

  delay(10);
}
