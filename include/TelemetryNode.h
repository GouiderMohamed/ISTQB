#ifndef TELEMETRY_NODE_H
#define TELEMETRY_NODE_H

#include "Interfaces.h"
#include <string>

enum class NodeStatus {
    OK,
    ALERT,
    SENSOR_FAULT,
    PUBLISH_FAILED
};

class TelemetryNode {
public:
    TelemetryNode(ISensorDriver& sensor,
                  IMqttPublisher& mqtt,
                  IActuator& actuator,
                  float defaultTempThreshold = 35.0f,
                  int analogCriticalThreshold = 3000);

    // Exécute un cycle complet de lecture, décision et publication
    NodeStatus runCycle();

    int getFaultCount() const;
    int getPendingMessages() const;

private:
    ISensorDriver& sensor_;
    IMqttPublisher& mqtt_;
    IActuator& actuator_;
    float tempThreshold_;
    int analogThreshold_;
    int faultCount_;
    int pendingMessages_;
};

#endif