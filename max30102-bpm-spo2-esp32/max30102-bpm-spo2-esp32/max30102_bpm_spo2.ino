#include <WiFi.h>
#include <PubSubClient.h>
#include "MAX30105.h"
#include "heartRate.h"
#include "credentials.h"   // ssid, password, mqtt_server, mqtt_port définis ici (non versionné)

WiFiClient espClient;
PubSubClient client(espClient);

// Topics MQTT
const char* mqtt_topic_bpm  = "suivie/bpm";
const char* mqtt_topic_spo2 = "suivie/spo2";

// Variables globales pour la fréquence cardiaque
float beatsPerMinute = 0;
int beatAvg = 0;
const byte RATE_SIZE = 4;
byte rates[RATE_SIZE];
byte rateSpot = 0;
long lastBeat = 0;
const int IR_THRESHOLD = 50000;
const int MIN_STABLE_IR_COUNT = 10;
int stableIRCount = 0;
float irValueSmoothed = 0.0;

// Variables pour SpO2
float spo2 = 0;
float ratio, R;
long redAC, irAC;              // long au lieu de int : marge de sécurité contre l'overflow
float redDC = 0, irDC = 0;

// Capteur MAX30102
MAX30105 particleSensor;

unsigned long lastSendTime = 0;
const unsigned long sendInterval = 1000; // 1 seconde

// Gestion reconnexion MQTT non bloquante
unsigned long lastMqttAttempt = 0;
const unsigned long mqttRetryInterval = 5000;

void setup_wifi() {
    Serial.print("Connexion au WiFi...");
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid, password);
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
        // Évite un blocage infini si le réseau est indisponible
        if (millis() - start > 20000) {
            Serial.println("\nÉchec de connexion WiFi, redémarrage...");
            ESP.restart();
        }
    }
    Serial.println("\nConnecté au WiFi");
}

void reconnect_mqtt() {
    // Non bloquant : une tentative par appel, espacée de mqttRetryInterval
    if (client.connected()) return;
    unsigned long now = millis();
    if (now - lastMqttAttempt < mqttRetryInterval) return;
    lastMqttAttempt = now;

    Serial.print("Connexion au broker MQTT...");
    if (client.connect("ESP32Client")) {
        Serial.println("Connecté !");
    } else {
        Serial.print("Échec, code: ");
        Serial.println(client.state());
    }
}

void setup_sensor() {
    if (!particleSensor.begin(Wire, I2C_SPEED_FAST)) {
        Serial.println("MAX30105 non détecté. Vérifiez les connexions.");
        while (1);
    }
    particleSensor.setup();
    particleSensor.setPulseAmplitudeRed(0x0A);
    particleSensor.setPulseAmplitudeIR(0x1F);   // IR activé : indispensable pour getIR()/checkForBeat()
    particleSensor.setPulseAmplitudeGreen(0);
}

void read_sensor_data() {
    long irValue = particleSensor.getIR();
    long redValue = particleSensor.getRed();
    irValueSmoothed = 0.5 * irValueSmoothed + 0.5 * irValue;

    if (irValueSmoothed > IR_THRESHOLD) {
        stableIRCount++;
    } else {
        stableIRCount = 0;
    }

    if (stableIRCount >= MIN_STABLE_IR_COUNT) {
        if (checkForBeat(irValueSmoothed)) {
            long delta = millis() - lastBeat;
            lastBeat = millis();
            beatsPerMinute = 60 / (delta / 1000.0);

            if (beatsPerMinute < 255 && beatsPerMinute > 20) {
                rates[rateSpot++] = (byte)beatsPerMinute;
                rateSpot %= RATE_SIZE;
                beatAvg = 0;
                for (byte x = 0; x < RATE_SIZE; x++) {
                    beatAvg += rates[x];
                }
                beatAvg /= RATE_SIZE;
            }
        }

        redAC = redValue - (long)redDC;
        irAC  = irValue  - (long)irDC;
        redDC = 0.99 * redDC + 0.01 * redValue;
        irDC  = 0.99 * irDC  + 0.01 * irValue;

        if (irAC > 0 && redAC > 0) {
            R = (float)redAC / (float)irAC;
            // Approximation linéaire simple (à calibrer/remplacer par la table
            // de référence du fabricant pour un usage médical/sécurité fiable)
            spo2 = 104 - (17 * R);
            if (spo2 > 100) spo2 = 100;
            if (spo2 < 0) spo2 = 0;
        }
    } else {
        beatsPerMinute = 0;
        beatAvg = 0;
        spo2 = 0;
    }
}

void send_data() {
    Serial.print("BPM: ");
    Serial.println(beatAvg);
    Serial.print("SpO2: ");
    Serial.println(spo2);

    String BPM = String(beatAvg);
    String SpO2 = String(spo2);

    client.publish(mqtt_topic_bpm, BPM.c_str());
    client.publish(mqtt_topic_spo2, SpO2.c_str());
}

void setup() {
    Serial.begin(115200);
    setup_wifi();
    client.setServer(mqtt_server, mqtt_port);
    setup_sensor();
}

void loop() {
    reconnect_mqtt();
    client.loop();
    read_sensor_data();

    unsigned long now = millis();
    if (now - lastSendTime >= sendInterval) {
        lastSendTime = now;
        send_data();
    }
}
