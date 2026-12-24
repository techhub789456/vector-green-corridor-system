#include <WiFi.h>
#include <PubSubClient.h>

const char* SSID = "YOUR_WIFI_SSID";
const char* PASSWORD = "YOUR_WIFI_PASSWORD";
const char* MQTT_BROKER = "broker.hivemq.com";
const char* CMD_TOPIC = "nie_agcs_2026/signal1/cmd";

const int GREEN_LED  = 25; // D25
const int RED_LED    = 26; // D26
const int STROBE_LED = 27; // D27
const int YELLOW_LED = 14; // D14
const int IR_SENSOR  = 33; // D33

WiFiClient espClient;
PubSubClient client(espClient);

bool overrideActive = false;
unsigned long lastStrobeTime = 0;
unsigned long overrideStartTime = 0;
bool strobeState = false;

void startNormalTraffic() {
  overrideActive = false;
  digitalWrite(RED_LED, HIGH);    // Red ON by default and after Yellow
  digitalWrite(GREEN_LED, LOW);   // Green OFF
  digitalWrite(YELLOW_LED, LOW);  // Yellow OFF
  digitalWrite(STROBE_LED, LOW);  // Blue OFF
  Serial.println("[STATE] Normal traffic flow restored (RED).");
}

void activateOverride() {
  overrideActive = true;
  overrideStartTime = millis();
  digitalWrite(GREEN_LED, HIGH);  // Green ON during override
  digitalWrite(RED_LED, LOW);     // Red OFF during override
  digitalWrite(YELLOW_LED, LOW);  // Yellow OFF
  Serial.println("[!] OVERRIDE ACTIVE: Green Corridor opened!");
}

void callback(char* topic, byte* payload, unsigned int length) {
  String message = "";
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  if (message == "OVERRIDE" && !overrideActive) {
    activateOverride();
  }
}

void reconnectMQTT() {
  while (!client.connected()) {
    String clientId = "NIE_Signal1_" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      client.subscribe(CMD_TOPIC);
      Serial.println("[MQTT] Subscribed to " + String(CMD_TOPIC));
    } else {
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  pinMode(STROBE_LED, OUTPUT);
  pinMode(YELLOW_LED, OUTPUT);
  pinMode(IR_SENSOR, INPUT_PULLUP);
  startNormalTraffic();

  WiFi.begin(SSID, PASSWORD);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n[WIFI] Connected!");

  client.setServer(MQTT_BROKER, 1883);
  client.setCallback(callback);
}

void loop() {
  if (!client.connected()) reconnectMQTT();
  client.loop();

  if (overrideActive) {
    // Rapid timer-slot strobe warning (100 ms toggle = 5 Hz full blink cycle)
    if (millis() - lastStrobeTime >= 100) {
      lastStrobeTime = millis();
      strobeState = !strobeState;
      digitalWrite(STROBE_LED, strobeState);
    }

    // Closed-loop IR sensor reset after 1-second post-override lockout
    if (millis() - overrideStartTime > 1000 && digitalRead(IR_SENSOR) == LOW) {
      Serial.println("[IR] Ambulance passed! Holding YELLOW for 3 seconds...");
      digitalWrite(GREEN_LED, LOW);
      digitalWrite(STROBE_LED, LOW);   // Blue turns OFF
      digitalWrite(YELLOW_LED, HIGH);  // Yellow stays ON for 3s
      delay(3000);
      startNormalTraffic();            // Yellow turns OFF, Red turns ON
    }
  }
}
