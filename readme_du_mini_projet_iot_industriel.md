# Mini-Projet IoT Industriel — Validation de Bout en Bout (GoogleMock, JMeter & HIL)

Ce dépôt présente la conception, le câblage matériel, les tests fonctionnels unitaires (avec **mocks**), les tests de charge/stress MQTT et la validation **Hardware-in-the-Loop (HIL)** d'un nœud IoT industriel basé sur **ESP32** et **Eclipse Mosquitto**.

---

## 1. Architecture du Système

Le système sous test (SUT) suit une chaîne de validation progressive alignée sur les bonnes pratiques **ISTQB** :

1. **Tests unitaires isolés (C++) :** Logique métier découpée via une interface abstraite et testée avec **GoogleTest / GoogleMock**.
2. **Tests de performance MQTT :** Génération de charge et modélisation de stress vers le broker **Mosquitto** local via **Apache JMeter**.
3. **Tests d'intégration matérielle (HIL) :** Exécution du firmware réel sur **ESP32 DevKit V1** avec capteurs et actionneur physiques.

```text
[DHT11 + Potentiomètre] ──► [ESP32 DevKit V1] ──(Wi-Fi / MQTT :1883)──► [Broker Mosquitto]
                                  │                                             ▲
                                  ▼                                             │
                            [LED d'alerte]                           [Apache JMeter / mosquitto_sub]
```

---

## 2. Matériel et Câblage (ESP32 DevKit V1)

> **Précaution électrique :** Débranchez toujours le câble USB avant de modifier un branchement. N'appliquez jamais de **5V** sur les broches d'entrée de l'ESP32 (notamment **GPIO 34**, limité à **3,3 V**).

| Composant | Broche du composant | Broche ESP32 / Rail | Rôle |
| :--- | :--- | :--- | :--- |
| **Alimentation breadboard** | Rail `+` / Rail `-` | `3V3` / `GND` | Distribution commune 3,3 V et masse |
| **DHT11 (module 3 broches)** | `S` (Signal) | `GPIO 4` | Lecture température & humidité |
| **DHT11 (module 3 broches)** | Milieu (`+` / VCC) | Rail `+` (`3V3`) | Alimentation capteur |
| **DHT11 (module 3 broches)** | `-` (GND) | Rail `-` (`GND`) | Masse capteur |
| **Potentiomètre** | Patte gauche / droite | `3V3` / `GND` | Pont diviseur analogique |
| **Potentiomètre** | Patte centrale (curseur) | `GPIO 34` | Entrée ADC (`0` à `4095`) |
| **LED d'alerte** | Patte longue (`+`, anode) | `GPIO 23` via **220–330 Ω** | Indication visuelle d'alerte / défaut |
| **LED d'alerte** | Patte courte (`-`, cathode) | Rail `-` (`GND`) | Masse LED |

---

## 3. Configuration Logicielle et Réseau

### 3.1 Paramètres Firmware (`ESP32`)
* **Wi-Fi / MQTT :**
  * `MQTT_PORT` : `1883`
  * `MQTT_SERVER` : Adresse IPv4 locale du PC hébergeant Mosquitto (ex. `192.168.1.170`).
* **Seuils métier :**
  * `TEMP_THRESHOLD = 35.0` °C
  * `POT_THRESHOLD = 3000` (valeur brute ADC 12 bits)
* **Topics MQTT :**
  * `factory/node1/telemetry` : Trames JSON nominales publiées toutes les 2 secondes :
    ```json
    {"temp":25.0,"humidity":50.0,"pot":1850,"alert":false}
    ```
  * `factory/node1/status` : Alerte en cas de lecture DHT11 invalide (`NaN`) :
    ```json
    {"status":"SENSOR_FAULT"}
    ```
  * `factory/node1/cmd` : Topic d'écoute de commandes pour le nœud.

### 3.2 Broker Eclipse Mosquitto (Windows)
Créer un fichier de configuration `mqtt.conf` (ex. `C:\Users\<utilisateur>\mqtt.conf`) :
```conf
listener 1883 0.0.0.0
allow_anonymous true
```

Lancer le broker dans un premier terminal (VS Code ou CMD) :
```cmd
"C:\Program Files\Mosquitto\mosquitto.exe" -c "C:\Users\<utilisateur>\mqtt.conf" -v
```

Écouter les messages dans un second terminal :
```cmd
"C:\Program Files\Mosquitto\mosquitto_sub.exe" -h localhost -t "factory/node1/#" -v
```

---

## 4. Tests Fonctionnels Unitaires (GoogleTest / GoogleMock)

Afin de valider la logique métier sans dépendre du capteur physique :
* Une interface abstraite (`IHumiditySensor`) définit la méthode virtuelle `readHumidity()`.
* Une classe simulée (`MockHumiditySensor`) utilise **GoogleMock** (`EXPECT_CALL(...).WillOnce(Return(...))`) pour injecter des valeurs de test déterministes :
  * **Trop sec :** humidité `< 30 %`
  * **Normal :** humidité entre `30 %` et `70 %`
  * **Trop humide :** humidité `> 70 %`
* Les assertions `EXPECT_TRUE` / `EXPECT_FALSE` confirment le comportement attendu de la logique d'alerte avant le déploiement embarqué.

---

## 5. Tests de Charge MQTT (Apache JMeter)

### 5.1 Configuration du Sampler *MQTT Publisher*
* **Provider URL :** `tcp://localhost:1883`
* **Topic :** `factory/jmeter/telemetry`
* **QoS :** `0` (*At Most Once*)
* **Clean Session :** **Coché**
* **Keep Alive :** `60` secondes
* **Username / Password :** Vides (mode anonyme)
* **Payload :** `{"temp":25.4,"humidity":60,"pot":1500,"alert":false}`

### 5.2 Résultats Obtenus
| Campagne | Configuration | Échantillons | Moy. (ms) | Max (ms) | Débit (msg/s) | Erreurs (%) | Statut |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **Run 1** | Paramètres par défaut | 2 000 | — | — | — | 2,50 % (50) | Échec (`32104`) |
| **Run 3** | Après correction (`Clean Session`, `Keep Alive = 60 s`) | 1 000 | 0 | 22 | 101,9 | **0,00 % (0)** | **Réussi** |

> Le débit mesuré (**101,9 msg/s**) dépasse largement le besoin nominal d'un nœud ESP32 (0,5 msg/s), confirmant une forte marge de scalabilité du broker.

---

## 6. Validation Matérielle (HIL) & Diagnostic

### Protocole de validation
1. **État nominal :** Potentiomètre `< 3000` → `alert: false`, LED sur `GPIO 23` éteinte.
2. **Déclenchement d'alerte :** Potentiomètre `> 3000` → `alert: true`, LED sur `GPIO 23` allumée.
3. **Gestion de panne capteur :** Si le DHT11 retourne `NaN`, le firmware publie `SENSOR_FAULT` sur `factory/node1/status` et allume la LED.

### Anomalie matérielle documentée (`DEF-HW-02`)
Un court-circuit interne sur le module **DHT11** a provoqué des lectures `nan` et des redémarrages (*brownout reset*) de l'ESP32. Le capteur défectueux a été isolé par mesure de sécurité, et un **mode de test temporaire** a été activé dans le firmware (`temp = 25.0`, `hum = 50.0`) pour valider intégralement la chaîne **Potentiomètre → ESP32 → Mosquitto → LED** en attendant son remplacement.

---

## 7. Structure du Rapport

Le rapport complet au format **LaTeX** (prêt pour **Overleaf** avec le compilateur **XeLaTeX** ou **LuaLaTeX**) est disponible dans le fichier `rapport_istqb_iot.tex`. Il inclut des emplacements réservés (*placeholders*) pour insérer :
* Le schéma d'architecture globale ;
* Les captures CMake / GoogleMock ;
* La configuration et le *Summary Report* JMeter ;
* La photo du circuit physique réel ;
* Les logs Mosquitto et Moniteur Série.