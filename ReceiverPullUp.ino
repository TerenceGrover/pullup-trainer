#include <WiFi.h>
#include <esp_now.h>
#include "esp_wifi.h"

#define ZAP_PIN 26  // GPIO pin connected to your zap circuit

void onDataReceive(const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len) {
  char payload[len + 1];
  memcpy(payload, incomingData, len);
  payload[len] = '\0';

  Serial.printf("Received from: %02X:%02X:%02X:%02X:%02X:%02X\n",
                recv_info->src_addr[0], recv_info->src_addr[1], recv_info->src_addr[2],
                recv_info->src_addr[3], recv_info->src_addr[4], recv_info->src_addr[5]);

  Serial.print("Payload: ");
  Serial.println(payload);

  if (strcmp(payload, "zap") == 0) {
    Serial.println("⚡ ZAP TRIGGERED ⚡");
    digitalWrite(ZAP_PIN, HIGH);  // ON
    delay(200);
    digitalWrite(ZAP_PIN, LOW); // OFF
    delay(2000);
  }
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);

  // Set channel to 4 for ESP-NOW sync
  esp_wifi_set_promiscuous(true);
  esp_wifi_set_channel(4, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous(false);
  WiFi.disconnect();

  Serial.print("MAC: ");
  Serial.println(WiFi.macAddress());

  // Prepare zap pin
  pinMode(ZAP_PIN, OUTPUT);
  digitalWrite(ZAP_PIN, LOW);  // Set it OFF by default

  // Init ESP-NOW
  if (esp_now_init() != ESP_OK) {
    Serial.println("ESP-NOW init failed, bye.");
    ESP.restart();
  }

  esp_now_register_recv_cb(onDataReceive);
  Serial.println("Listening for electric vengeance...");
}

void loop() {
  delay(10);  // Don't spin for no reason
}
