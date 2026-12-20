#ifndef INTERFACES_H
#define INTERFACES_H

#include <string>

struct SensorReading
{
    float temperature; // en °C (DHT11)
    float humidity;    // en % (DHT11)
    int analogRaw;     // 0 à 4095 (Potentiomètre sur GPIO 34)
    bool valid;        // false si erreur de lecture capteur (NaN, etc.)
};

class ISensorDriver
{
public:
    virtual ~ISensorDriver() = default;
    virtual SensorReading read() = 0;
};

class IMqttPublisher
{
public:
    virtual ~IMqttPublisher() = default;
    virtual bool publish(const std::string &topic, const std::string &payload) = 0;
};

class IActuator
{
public:
    virtual ~IActuator() = default;
    virtual void setAlertState(bool on) = 0;
};

#endif