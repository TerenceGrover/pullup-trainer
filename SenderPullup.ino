#include <WiFi.h>
#include <esp_now.h>
#include "esp_wifi.h"
#include <TM1637Display.h>

// Displays
#define CLK1 13
#define DIO1 17
TM1637Display displayHigh(CLK1, DIO1);

#define CLK2 22
#define DIO2 23
TM1637Display displayScore(CLK2, DIO2);

// MAC address of the receiver
uint8_t broadcastAddress[] = {0xD4, 0x8C, 0x49, 0x56, 0xE1, 0x30};

// Pins
const int SWITCH_PINS[4] = {14, 26, 33, 35};
const int LED_PINS[4] = {16, 5, 19, 21};

// Timings
const long ZAP_TIMEOUT_MS = 3000;
const long LED_OFF_DELAY_MS = 1000;

bool gameActive = true;
bool waitingForStart = true;
int score = 0;
int highscore = 0;

void OnDataSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
  Serial.print("\r\nESP-NOW Send Status: ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail");
}

void updateDisplays() {
  displayScore.showNumberDec(score, true, 4, 0);
  showFlipped(displayHigh, highscore);
}

void setup() {
  Serial.begin(115200);
  Serial.println("ESP32 Game Controller Starting...");

  // Test displays
  displayScore.setBrightness(7);
  displayHigh.setBrightness(7);

  displayScore.showNumberDec(8888);  // Full test pattern
  displayHigh.showNumberDec(8888);
  delay(1000);
  displayScore.clear();
  displayHigh.clear();

  updateDisplays();

  // WiFi & ESP-NOW
  WiFi.mode(WIFI_STA);
  delay(100);

  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(4, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);
  Serial.print("Forced to WiFi Channel: ");
  Serial.println(WiFi.channel());

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    ESP.restart();
  }
  esp_now_register_send_cb(OnDataSent);

  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = 4;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add peer");
  } else {
    Serial.println("Peer added successfully.");
  }

  for (int i = 0; i < 4; i++) {
    pinMode(LED_PINS[i], OUTPUT);
    digitalWrite(LED_PINS[i], LOW);
    pinMode(SWITCH_PINS[i], INPUT_PULLUP);
  }

  randomSeed(analogRead(0));
  Serial.println("Setup is complete");
}

void loop() {
  static unsigned long lastLogTime = 0;
  const unsigned long LOG_INTERVAL = 250;  // Log every 250ms

  if (millis() - lastLogTime >= LOG_INTERVAL) {
    Serial.print("[GPIO] Inputs: ");
    for (int i = 0; i < 4; i++) {
      int val = digitalRead(SWITCH_PINS[i]);
      Serial.print("Pin ");
      Serial.print(SWITCH_PINS[i]);
      Serial.print(": ");
      Serial.print(val == LOW ? "PRESSED" : "HIGH");
      Serial.print(" | ");
    }
    Serial.println();
    lastLogTime = millis();
  }

  if (waitingForStart) {
    static int ledIndex = 0;
    static unsigned long lastChange = 0;
    const long LED_CYCLE_DELAY = 1000;

    if (millis() - lastChange > LED_CYCLE_DELAY) {
      for (int i = 0; i < 4; i++) {
        digitalWrite(LED_PINS[i], LOW);
      }
      digitalWrite(LED_PINS[ledIndex], HIGH);
      ledIndex = (ledIndex + 1) % 4;
      lastChange = millis();
      Serial.println("Menu cycling LED...");
    }

    for (int i = 0; i < 4; i++) {
      if (digitalRead(SWITCH_PINS[i]) == LOW) {
        Serial.print("Button ");
        Serial.print(i);
        Serial.println(" pressed in menu");
        delay(50);
        if (digitalRead(SWITCH_PINS[i]) == LOW) {
          while (digitalRead(SWITCH_PINS[i]) == LOW) delay(10);
          waitingForStart = false;
          gameActive = true;
          for (int j = 0; j < 4; j++) digitalWrite(LED_PINS[j], LOW);
          Serial.println("Game started!");
          break;
        }
      }
    }
    return;
  }

  if (!gameActive) {
    Serial.println("The game is off");
    delay(5000);
    return;
  }

  int randomIndex = random(0, 4);
  int currentLED = LED_PINS[randomIndex];
  int currentSwitch = SWITCH_PINS[randomIndex];

  digitalWrite(currentLED, HIGH);
  unsigned long startTime = millis();
  bool switchPressed = false;

  while (millis() - startTime < ZAP_TIMEOUT_MS) {
    if (digitalRead(currentSwitch) == LOW) {
      delay(50);
      if (digitalRead(currentSwitch) == LOW) {
        switchPressed = true;
        while (digitalRead(currentSwitch) == LOW) delay(10);
        break;
      }
    }
    delay(10);
  }

  digitalWrite(currentLED, LOW);

  if (switchPressed) {
    score++;
    if (score > highscore) highscore = score;

    Serial.print("Score: ");
    Serial.println(score);
    updateDisplays();
    delay(LED_OFF_DELAY_MS);
  } else {
    Serial.println("Failed this round!");

    if (score > highscore) {
      highscore = score;
      updateDisplays();
      Serial.println("New highscore set!");
    } else {
      const char *payload = "zap";
      esp_err_t result = esp_now_send(broadcastAddress, (uint8_t *)payload, strlen(payload));
      if (result == ESP_OK) Serial.println("Zap sent");
      else Serial.println("Zap couldn't send");
    }

    score = 0;
    updateDisplays();
    gameActive = false;
    Serial.println("Returning to base state in 3 sec...");
    delay(3000);
    waitingForStart = true;
  }
}

void showFlipped(TM1637Display &disp, int number) {
  uint8_t data[4];
  for (int i = 3; i >= 0; i--) {
    data[i] = disp.encodeDigit(number % 10);
    number /= 10;
  }
  for (int i = 0; i < 2; i++) {
    uint8_t tmp = data[i];
    data[i] = data[3 - i];
    data[3 - i] = tmp;
  }
  disp.setSegments(data);
}
