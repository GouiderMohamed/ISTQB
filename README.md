# Mini-Projet IoT Industriel — Validation de Bout en Bout (GoogleMock, JMeter & HIL)

Ce dépôt présente la conception, le câblage matériel, les tests fonctionnels unitaires (avec **mocks**), les tests de charge/stress MQTT et la validation **Hardware-in-the-Loop (HIL)** d'un nœud IoT industriel basé sur **ESP32** et **Eclipse Mosquitto**.

![Montage matériel HIL annoté](Figures/Figure1.png)

---

## 1. Architecture du Système

Le système sous test (SUT) suit une chaîne de validation progressive alignée sur les bonnes pratiques **ISTQB** :

1. **Tests unitaires isolés (C++) :** la logique métier `TelemetryNode` est découplée du matériel par des interfaces (`ISensorDriver`, `IMqttPublisher`, `IActuator`) et testée avec **GoogleTest / GoogleMock**.
2. **Tests de performance MQTT :** génération de charge et modélisation de stress vers le broker **Mosquitto** local via **Apache JMeter** (plan `MQTT Publisher.jmx`).
3. **Tests d'intégration matérielle (HIL) :** exécution du firmware réel sur **ESP32 DevKit V1** avec capteur DHT11, potentiomètre et LED d'alerte physiques.

```text
[DHT11 + Potentiomètre] ──► [ESP32 DevKit V1] ──(Wi-Fi / MQTT :1883)──► [Broker Mosquitto]
                                  │                                             ▲
                                  ▼                                             │
                            [LED d'alerte]                           [Apache JMeter / mosquitto_sub]
```

---

## 2. Matériel et Câblage (ESP32 DevKit V1)

> **Précaution électrique :** débranchez toujours le câble USB avant de modifier un branchement. N'appliquez jamais de **5 V** sur les broches d'entrée de l'ESP32 (notamment **GPIO 34**, limité à **3,3 V**).

| Composant | Broche du composant | Broche ESP32 / Rail | Rôle |
| :--- | :--- | :--- | :--- |
| **Alimentation breadboard** | Rail `+` / Rail `-` | `3V3` / `GND` | Distribution commune 3,3 V et masse |
| **DHT11 (module 3 broches)** | `S` (Signal) | `GPIO 22` | Lecture température & humidité |
| **DHT11 (module 3 broches)** | Milieu (`+` / VCC) | Rail `+` (`3V3`) | Alimentation capteur |
| **DHT11 (module 3 broches)** | `-` (GND) | Rail `-` (`GND`) | Masse capteur |
| **Potentiomètre** | Patte gauche / droite | `3V3` / `GND` | Pont diviseur analogique |
| **Potentiomètre** | Patte centrale (curseur) | `GPIO 34` | Entrée ADC (`0` à `4095`) |
| **LED d'alerte** | Patte longue (`+`, anode) | `GPIO 23` via **220–330 Ω** | Indication visuelle d'alerte / défaut |
| **LED d'alerte** | Patte courte (`-`, cathode) | Rail `-` (`GND`) | Masse LED |

---

## 3. Configuration Logicielle et Réseau

### 3.1 Paramètres Firmware (`ESP32`)

> Les identifiants Wi-Fi et l'adresse du broker sont des **placeholders** dans le dépôt. Remplacez-les localement avant de flasher l'ESP32, sans les committer.

* **Wi-Fi / MQTT :**
  * `WIFI_SSID` : `YOUR_SSID` (à remplacer localement)
  * `WIFI_PASSWORD` : `YOUR_PASSWORD` (à remplacer localement)
  * `MQTT_SERVER` : `192.168.1.100` (adresse IPv4 locale du PC hébergeant Mosquitto, à adapter)
  * `MQTT_PORT` : `1883`
* **Broches :** DHT11 `GPIO 22`, potentiomètre `GPIO 34`, LED `GPIO 23`
* **Seuils métier (identiques aux tests C++) :**
  * `TEMP_THRESHOLD = 35.0` °C
  * `POT_THRESHOLD = 3000` (valeur brute ADC 12 bits)
* **Topics MQTT :**
  * `factory/node1/telemetry` : trames JSON nominales publiées toutes les 2 secondes :
    ```json
    {"temp":25.0,"humidity":50.0,"pot":1850,"alert":false}
    ```
  * `factory/node1/status` : alerte en cas de lecture DHT11 invalide (`NaN`) :
    ```json
    {"status":"SENSOR_FAULT"}
    ```
  * `factory/node1/cmd` : topic d'écoute de commandes pour le nœud.

### 3.2 Broker Eclipse Mosquitto (Windows)

Créer un fichier de configuration `mqtt.conf` (ex. `C:\Users\<utilisateur>\mqtt.conf`) :

```conf
listener 1883 0.0.0.0
allow_anonymous true
```

Lancer le broker dans un premier terminal (PowerShell ou CMD) :

```powershell
& "C:\Program Files\Mosquitto\mosquitto.exe" -c "C:\Users\<utilisateur>\mqtt.conf" -v
```

Écouter les messages dans un second terminal :

```powershell
& "C:\Program Files\Mosquitto\mosquitto_sub.exe" -h localhost -t "factory/node1/#" -v
```

---

## 4. Tests Fonctionnels Unitaires (GoogleTest / GoogleMock)

La logique métier `TelemetryNode` est isolée du matériel par trois interfaces mockées avec **GoogleMock** (`ISensorDriver`, `IMqttPublisher`, `IActuator`). Cinq cas déterministes sont vérifiés :

| Test GoogleMock | Entrée injectée | Comportement attendu |
| :--- | :--- | :--- |
| `NominalCase_ReturnsOkAndPublishesJson` | `{24.5; 55.0; 1200; true}` ; publish OK | `NodeStatus::OK`, LED éteinte, trame JSON `"alert":false`, `faultCount=0` |
| `BoundaryTemp_ExactlyAtThreshold_IsOk` | `{35.0; 50.0; 3000; true}` (limites exactes) | Comparaison stricte `>` : `OK`, LED éteinte |
| `PotentiometerAboveThreshold_TriggersAlert` | `{22.0; 45.0; 3001; true}` | `NodeStatus::ALERT`, LED allumée, `"alert":true` publié |
| `SensorNaN_ReportsFaultAndTurnsOnAlertLed` | `{NAN; 50.0; 1000; true}` | `SENSOR_FAULT`, LED allumée, publication `SENSOR_FAULT` sur `status`, `faultCount=1` |
| `MqttFailure_IncrementsPendingMessages` | `{25.0; 50.0; 500; true}` ; publish retourne `false` | `PUBLISH_FAILED`, `pendingMessages=1`, LED éteinte |

### Compilation et exécution (CMake + C++17)

Le dépôt utilise **GoogleTest / GoogleMock** comme sous-module Git : clonez avec `--recursive` (ou lancez `git submodule update --init`).

```powershell
git clone --recursive https://github.com/GouiderMohamed/ISTQB.git
cd ISTQB
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Résultat attendu : **5 tests sur 5 réussis** (`5/5 PASS`).

---

## 5. Tests de Charge MQTT (Apache JMeter)

Le plan d'essai est fourni dans `MQTT Publisher.jmx` (**Apache JMeter 5.6**, plugin MQTT).

### 5.1 Configuration du Sampler *MQTT Publisher*

* **Provider URL :** `tcp://localhost:1883`
* **Topic :** `factory/jmeter/telemetry`
* **QoS :** `0` (*At Most Once*)
* **Clean Session :** **coché**
* **Keep Alive :** `60` secondes
* **Username / Password :** vides (mode anonyme)
* **Payload :** `{"temp":25.4,"humidity":60,"pot":1500,"alert":false}`

### 5.2 Profil d'injection

| Paramètre | Valeur |
| :--- | :--- |
| Utilisateurs virtuels (Threads) | 50 |
| Ramp-up | 10 s |
| Itérations (Loop Count) | 50 |
| Échantillons générés | 2 500 |

### 5.3 Résultats obtenus

| Campagne | Configuration | Échantillons | Moy. (ms) | Max (ms) | Débit (msg/s) | Erreurs (%) | Statut |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **Run 1** | Paramètres par défaut | 2 000 | — | — | — | 2,50 % (50) | Échec (`32104`) |
| **Run 3** | Après correction (`Clean Session`, `Keep Alive = 60 s`) | 2 500 | 0 | 42 | 254,8 | **0,00 % (0)** | **Réussi** |

> Le débit mesuré (**254,8 msg/s**, écart-type 1,38 ms) dépasse très largement le besoin nominal d'un nœud ESP32 (0,5 msg/s), confirmant une forte marge de scalabilité du broker.

![Summary Report JMeter — Run 3](Figures/Figure5.png)

---

## 6. Validation Matérielle (HIL) & Diagnostic

### Protocole de validation

1. **État nominal :** potentiomètre `< 3000` (et température `≤ 35 °C`) → `alert: false`, LED sur `GPIO 23` éteinte.
2. **Déclenchement d'alerte :** potentiomètre `> 3000` (ou température `> 35 °C`) → `alert: true`, LED sur `GPIO 23` allumée.
3. **Gestion de panne capteur :** si le DHT11 retourne `NaN`, le firmware publie `SENSOR_FAULT` sur `factory/node1/status` et allume la LED.

### Anomalie matérielle documentée (`DEF-HW-02`)

Un court-circuit interne sur le module **DHT11** a provoqué des lectures `nan` et des redémarrages (*brownout reset*) de l'ESP32. Le capteur défectueux a été isolé par mesure de sécurité, et un **mode de test temporaire** a été activé dans le firmware (`temp = 25.0`, `hum = 50.0`) pour valider intégralement la chaîne **Potentiomètre → ESP32 → Mosquitto → LED** en attendant son remplacement. Le firmware publié lit à nouveau le capteur (`dht.readTemperature()` / `dht.readHumidity()`), le mode de test restant documenté en commentaire.

---

## 7. Structure du Dépôt

```text
.
├── CMakeLists.txt
├── Figures/                       # captures et montage utilisés dans le rapport
├── Firmware_Esp32/
│   └── Firmware/
│       └── Firmware.ino           # firmware ESP32 (Wi-Fi, MQTT, DHT11, LED)
├── GTexterne/
│   └── googletest/                # sous-module Git (GoogleTest / GoogleMock)
├── include/
│   ├── TelemetryNode.h
│   └── interfaces.h
├── src/
│   └── TelemetryNode.cpp
├── tests/
│   └── test_telemetry.cpp
└── MQTT Publisher.jmx             # plan JMeter MQTT Publisher
```

---

## 8. Sécurité

* Les identifiants Wi-Fi et l'adresse du broker sont volontairement remplacés par des placeholders (`YOUR_SSID`, `YOUR_PASSWORD`, `192.168.1.100`).
* Le broker Mosquitto est configuré en mode anonyme sans TLS **uniquement pour le banc de test local** ; en production, activez l'authentification et chiffrez les échanges.
