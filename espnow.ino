#include <ArduinoJson.h>
#include <ESP8266WiFi.h>
#include <espnow.h>

struct Node {
  const char* name;
  uint8_t mac[6];
};

Node nodes[] = {
  {"desk0_Lights", {0xC8, 0x2B, 0x96, 0x1E, 0x90, 0xDF}},
  {"desk1_Lights", {0x84, 0xF3, 0xEB, 0xBF, 0x69, 0x9B}},
  {"main_Lights",  {0xD8, 0xBF, 0xC0, 0x0F, 0xCE, 0xE1}},
  {"floor_Lights", {0xBC, 0xDD, 0xC2, 0x97, 0x2B, 0xB7}},
};
const int nodeCount = sizeof(nodes) / sizeof(nodes[0]);

Node* findNodeByName(const String& name) {
  for (int i = 0; i < nodeCount; i++) {
    if (name == nodes[i].name) return &nodes[i];
  }
  return nullptr;
}

Node* findNodeByMac(const uint8_t* mac) {
  for (int i = 0; i < nodeCount; i++) {
    if (memcmp(mac, nodes[i].mac, 6) == 0) return &nodes[i];
  }
  return nullptr;
}

// ESP-NOW -> UART:  {"id":"x","1":0,"2":1}  =>  name-1-0 / name-2-1
void onNodeMessage(uint8_t* mac, uint8_t* data, uint8_t len) {
  Node* node = findNodeByMac(mac);
  if (!node) return;

  StaticJsonDocument<300> json;
  if (deserializeJson(json, data, len)) return;

  for (JsonPair channel : json.as<JsonObject>()) {
    if (strcmp(channel.key().c_str(), "id") == 0) continue;

    Serial.print(node->name);
    Serial.print('-');
    Serial.print(channel.key().c_str());
    Serial.print('-');
    Serial.println(channel.value().as<int>());
  }
}

// UART -> ESP-NOW:  name-2-1  =>  {"2":1}
void sendToNode(Node* node, int channel, int value) {
  StaticJsonDocument<100> json;
  json[String(channel)] = value;

  char message[100];
  size_t length = serializeJson(json, message);
  esp_now_send(node->mac, (uint8_t*)message, length);
}

void handleUartLine(String line) {
  int firstDash = line.indexOf('-');
  int secondDash = line.indexOf('-', firstDash + 1);
  if (firstDash < 0 || secondDash < 0) return;

  String name = line.substring(0, firstDash);
  int channel = line.substring(firstDash + 1, secondDash).toInt();
  String value = line.substring(secondDash + 1);

  Node* node = findNodeByName(name);
  if (!node) return;
  if (channel < 1) return;
  if (value != "0" && value != "1") return;

  sendToNode(node, channel, value.toInt());
}

void setup() {
  Serial.begin(115200);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();

  if (esp_now_init() != 0) return;

  esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
  esp_now_register_recv_cb(onNodeMessage);

  for (int i = 0; i < nodeCount; i++) {
    esp_now_add_peer(nodes[i].mac, ESP_NOW_ROLE_COMBO, 1, NULL, 0);
  }
}

void loop() {
  if (!Serial.available()) return;

  String line = Serial.readStringUntil('\n');
  line.trim();
  handleUartLine(line);
}
