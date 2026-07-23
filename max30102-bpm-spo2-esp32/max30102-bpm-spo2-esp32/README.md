# Capteur BPM / SpO2 (MAX30102) sur ESP32 — publication MQTT

Lecture de la fréquence cardiaque (BPM) et de la saturation en oxygène (SpO2)
avec un capteur MAX30102 sur ESP32, publication des mesures via MQTT.

## Matériel
- ESP32
- Capteur MAX30102 (MAX30105 lib)

## Bibliothèques Arduino requises
- `WiFi.h` (core ESP32)
- `PubSubClient`
- `SparkFun MAX3010x Pulse and Proximity Sensor Library` (fournit `MAX30105.h` et `heartRate.h`)

## Installation

1. Copier `credentials.h.example` en `credentials.h` :
   ```bash
   cp credentials.h.example credentials.h
   ```
2. Renseigner votre SSID/mot de passe Wi-Fi et le broker MQTT dans `credentials.h`.
   Ce fichier est ignoré par `.gitignore` et ne doit jamais être commité.
3. Ouvrir `max30102_bpm_spo2.ino` dans l'IDE Arduino, sélectionner la carte ESP32,
   flasher.

## Topics MQTT publiés
- `suivie/bpm` — fréquence cardiaque moyenne (BPM)
- `suivie/spo2` — saturation en oxygène estimée (%)

## Corrections apportées au code original
- Ajout de `setPulseAmplitudeIR()` : la LED IR n'était pas activée, ce qui
  empêchait `getIR()`/`checkForBeat()` de fonctionner correctement.
- Reconnexion Wi-Fi/MQTT non bloquante (au lieu de `delay()` bloquants dans
  `loop()`), avec redémarrage automatique en cas d'échec Wi-Fi prolongé.
- Identifiants Wi-Fi/MQTT externalisés dans `credentials.h` (non versionné).
- `redAC`/`irAC` passés en `long` pour éviter tout risque d'overflow.
- Valeur SpO2 clampée entre 0 et 100.

## Notes
- La formule SpO2 utilisée (`104 - 17*R`) est une approximation linéaire simple.
  Pour un usage fiable, il est recommandé de calibrer avec la table de référence
  du fabricant du capteur.
