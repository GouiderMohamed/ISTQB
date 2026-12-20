#include "../include/TelemetryNode.h"
#include <cmath>
#include <sstream>
#include <iomanip>

TelemetryNode::TelemetryNode(ISensorDriver &sensor,
                             IMqttPublisher &mqtt,
                             IActuator &actuator,
                             float defaultTempThreshold,
                             int analogCriticalThreshold)
    : sensor_(sensor),
      mqtt_(mqtt),
      actuator_(actuator),
      tempThreshold_(defaultTempThreshold),
      analogThreshold_(analogCriticalThreshold),
      faultCount_(0),
      pendingMessages_(0) {}

NodeStatus TelemetryNode::runCycle()
{
    SensorReading r = sensor_.read();

    // 1. Détection de défaut capteur (NaN, hors plage physique ou flag valid=false)
    if (!r.valid || (r.temperature != r.temperature) ||
        (r.humidity != r.humidity) ||
        r.temperature < -40.0f || r.temperature > 80.0f ||
        r.humidity < 0.0f || r.humidity > 100.0f ||
        r.analogRaw < 0 || r.analogRaw > 4095)
    {
        faultCount_++;
        actuator_.setAlertState(true); // Sécurité : allume la LED en cas de défaut
        mqtt_.publish("factory/node1/status", "{\"status\":\"SENSOR_FAULT\"}");
        return NodeStatus::SENSOR_FAULT;
    }

    // 2. Évaluation des seuils d'alerte (Température DHT11 OU Potentiomètre)
    bool isAlert = (r.temperature > tempThreshold_) || (r.analogRaw > analogThreshold_);
    actuator_.setAlertState(isAlert);

    // 3. Construction de la trame JSON
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1)
        << "{\"temp\":" << r.temperature
        << ",\"humidity\":" << r.humidity
        << ",\"pot\":" << r.analogRaw
        << ",\"alert\":" << (isAlert ? "true" : "false") << "}";

    // 4. Publication MQTT
    bool ok = mqtt_.publish("factory/node1/telemetry", oss.str());
    if (!ok)
    {
        pendingMessages_++;
        return NodeStatus::PUBLISH_FAILED;
    }

    return isAlert ? NodeStatus::ALERT : NodeStatus::OK;
}

int TelemetryNode::getFaultCount() const { return faultCount_; }
int TelemetryNode::getPendingMessages() const { return pendingMessages_; }