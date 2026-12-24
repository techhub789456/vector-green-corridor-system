#include <WiFi.h>
#include <PubSubClient.h>
#include <TinyGPSPlus.h>

const char* SSID = "YOUR_WIFI_SSID";
const char* PASSWORD = "YOUR_WIFI_PASSWORD";
const char* MQTT_BROKER = "broker.hivemq.com";
const char* GPS_TOPIC = "nie_agcs_2026/ambulance/gps";
const char* CMD_TOPIC = "nie_agcs_2026/ambulance/cmd";  // Remote start/reset topic

// Set to true for indoor tabletop demo; false for outdoor NEO-6M satellite lock
const bool SIMULATION_MODE = true;
const int BOOT_BTN = 0;

TinyGPSPlus gps;
HardwareSerial gpsSerial(2);  // RX2 = GPIO 16, TX2 = GPIO 17
WiFiClient espClient;
PubSubClient client(espClient);

// Simulated route passing Signal 1 (12.2842, 76.6411) and Signal 2 (12.2885, 76.6450)
double simLat = 12.2805;
double simLon = 76.6375;
bool journeyStarted = false;
unsigned long lastPublish = 0;

void startSimulation() {
  simLat = 12.2805;
  simLon = 76.6375;
  journeyStarted = true;
  Serial.println("[DEMO] Ambulance dispatch started! Moving toward Signal 1 & 2...");
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  msg.trim();

  if (SIMULATION_MODE && (msg == "START" || msg == "RESET")) {
    startSimulation();
  }
}

void reconnectMQTT() {
  while (!client.connected()) {
    String clientId = "NIE_Ambulance_" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      Serial.println("[MQTT] Ambulance connected to broker.");
      client.subscribe(CMD_TOPIC);  // Listen for laptop dispatch command
    } else {
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  gpsSerial.begin(9600, SERIAL_8N1, 16, 17);
  pinMode(BOOT_BTN, INPUT_PULLUP);

  WiFi.begin(SSID, PASSWORD);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n[WIFI] Connected!");
  client.setServer(MQTT_BROKER, 1883);
  client.setCallback(mqttCallback);
}

void loop() {
  if (!client.connected()) reconnectMQTT();
  client.loop();

  while (gpsSerial.available() > 0) {
    gps.encode(gpsSerial.read());
  }

  // Backup physical BOOT button trigger
  if (SIMULATION_MODE && digitalRead(BOOT_BTN) == LOW) {
    delay(250);
    startSimulation();
  }

  if (millis() - lastPublish >= 1000) {
    lastPublish = millis();
    double latToSend = 0.0, lonToSend = 0.0;
    bool validData = false;

    if (SIMULATION_MODE) {
      if (journeyStarted) {
        simLat += 0.00035;  // Advances ~53 m per second along route
        simLon += 0.00033;
        if (simLat > 12.2920) {
          journeyStarted = false;
          Serial.println("[DEMO] Route completed. Send START from laptop to run again.");
        }
      }
      latToSend = simLat;
      lonToSend = simLon;
      validData = true;
    } else if (gps.location.isValid()) {
      latToSend = gps.location.lat();
      lonToSend = gps.location.lng();
      validData = true;
    } else {
      Serial.println("[GPS] Searching for satellites (take NEO-6M outdoors)...");
    }

    if (validData) {
      String payload = "{\"lat\":" + String(latToSend, 6) + ",\"lon\":" + String(lonToSend, 6) + "}";
      client.publish(GPS_TOPIC, payload.c_str());
      Serial.println("[TX] " + payload);
    }
  }
}
