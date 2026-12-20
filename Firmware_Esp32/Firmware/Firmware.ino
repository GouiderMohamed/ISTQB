#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

// --- Configuration Wi-Fi & MQTT ---
const char* WIFI_SSID     = "YOUR_SSID";       // à remplacer par votre SSID local
const char* WIFI_PASSWORD = "YOUR_PASSWORD";   // à remplacer par votre mot de passe local
const char* MQTT_SERVER   = "192.168.1.100";   // IP IPv4 du PC Windows (à adapter)
const int   MQTT_PORT     = 1883;

// --- Broches matérielles ---
#define DHTPIN   22
#define DHTTYPE  DHT11
#define POT_PIN  34
#define LED_PIN  23

// --- Seuils métier (identiques aux tests C++) ---
const float TEMP_THRESHOLD = 35.0;
const int   POT_THRESHOLD  = 3000;

DHT dht(DHTPIN, DHTTYPE);
WiFiClient espClient;
PubSubClient mqtt(espClient);

unsigned long lastSend = 0;

void connectWiFi() {
    Serial.print("Connexion WiFi");
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("\nWiFi OK - IP: " + WiFi.localIP().toString());
}

void reconnectMQTT() {
    while (!mqtt.connected()) {
        Serial.print("Connexion MQTT...");
        if (mqtt.connect("ESP32_Node1")) {
            Serial.println("OK");
            mqtt.subscribe("factory/node1/cmd");
        } else {
            Serial.print("Echec rc=");
            Serial.println(mqtt.state());
            delay(2000);
        }
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);
    dht.begin();
    connectWiFi();
    mqtt.setServer(MQTT_SERVER, MQTT_PORT);
}

void loop() {
    if (WiFi.status() != WL_CONNECTED) connectWiFi();
    if (!mqtt.connected()) reconnectMQTT();
    mqtt.loop();

    if (millis() - lastSend >= 2000) { // Envoi toutes les 2 secondes
        lastSend = millis();

        // Mode de test temporaire (DEF-HW-02 : DHT11 défectueux) :
        // float temp = 25.0;
        // float hum  = 50.0;
        float temp = dht.readTemperature();
        float hum  = dht.readHumidity();
        int potRaw = analogRead(POT_PIN);

        if (isnan(temp) || isnan(hum)) {
            digitalWrite(LED_PIN, HIGH);
            mqtt.publish("factory/node1/status", "{\"status\":\"SENSOR_FAULT\"}");
            Serial.println("[FAULT] Lecture DHT11 invalide");
            Serial.println(temp);
            Serial.println(hum);
            Serial.println(potRaw);
            return;
        }

        bool isAlert = (temp > TEMP_THRESHOLD) || (potRaw > POT_THRESHOLD);
        digitalWrite(LED_PIN, isAlert ? HIGH : LOW);

        char payload[128];
        snprintf(payload, sizeof(payload),
                 "{\"temp\":%.1f,\"humidity\":%.1f,\"pot\":%d,\"alert\":%s}",
                 temp, hum, potRaw, isAlert ? "true" : "false");

        mqtt.publish("factory/node1/telemetry", payload);
        Serial.printf("[PUB] %s | Heap=%u\n", payload, ESP.getFreeHeap());
    }
}