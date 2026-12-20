#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "../include/TelemetryNode.h"
#include <cmath>

using ::testing::_;
using ::testing::HasSubstr;
using ::testing::Return;

class MockSensor : public ISensorDriver
{
public:
    MOCK_METHOD(SensorReading, read, (), (override));
};

class MockMqtt : public IMqttPublisher
{
public:
    MOCK_METHOD(bool, publish, (const std::string &topic, const std::string &payload), (override));
};

class MockActuator : public IActuator
{
public:
    MOCK_METHOD(void, setAlertState, (bool on), (override));
};

TEST(TelemetryNodeTest, NominalCase_ReturnsOkAndPublishesJson)
{
    MockSensor sensor;
    MockMqtt mqtt;
    MockActuator actuator;
    TelemetryNode node(sensor, mqtt, actuator, 35.0f, 3000);

    SensorReading r{24.5f, 55.0f, 1200, true};
    EXPECT_CALL(sensor, read()).WillOnce(Return(r));
    EXPECT_CALL(actuator, setAlertState(false)).Times(1);
    EXPECT_CALL(mqtt, publish("factory/node1/telemetry", HasSubstr("\"alert\":false")))
        .WillOnce(Return(true));

    EXPECT_EQ(node.runCycle(), NodeStatus::OK);
    EXPECT_EQ(node.getFaultCount(), 0);
}

TEST(TelemetryNodeTest, BoundaryTempExactlyAtThreshold_IsOk)
{
    MockSensor sensor;
    MockMqtt mqtt;
    MockActuator actuator;
    TelemetryNode node(sensor, mqtt, actuator, 35.0f, 3000);

    SensorReading r{35.0f, 50.0f, 3000, true}; // Limite exacte
    EXPECT_CALL(sensor, read()).WillOnce(Return(r));
    EXPECT_CALL(actuator, setAlertState(false)).Times(1);
    EXPECT_CALL(mqtt, publish(_, _)).WillOnce(Return(true));

    EXPECT_EQ(node.runCycle(), NodeStatus::OK);
}

TEST(TelemetryNodeTest, PotentiometerAboveThreshold_TriggersAlert)
{
    MockSensor sensor;
    MockMqtt mqtt;
    MockActuator actuator;
    TelemetryNode node(sensor, mqtt, actuator, 35.0f, 3000);

    SensorReading r{22.0f, 45.0f, 3001, true}; // 1 point au-dessus de la limite
    EXPECT_CALL(sensor, read()).WillOnce(Return(r));
    EXPECT_CALL(actuator, setAlertState(true)).Times(1);
    EXPECT_CALL(mqtt, publish("factory/node1/telemetry", HasSubstr("\"alert\":true")))
        .WillOnce(Return(true));

    EXPECT_EQ(node.runCycle(), NodeStatus::ALERT);
}

TEST(TelemetryNodeTest, SensorNaN_ReportsFaultAndTurnsOnAlertLed)
{
    MockSensor sensor;
    MockMqtt mqtt;
    MockActuator actuator;
    TelemetryNode node(sensor, mqtt, actuator, 35.0f, 3000);

    SensorReading r{NAN, 50.0f, 1000, true};
    EXPECT_CALL(sensor, read()).WillOnce(Return(r));
    EXPECT_CALL(actuator, setAlertState(true)).Times(1);
    EXPECT_CALL(mqtt, publish("factory/node1/status", HasSubstr("SENSOR_FAULT")))
        .WillOnce(Return(true));

    EXPECT_EQ(node.runCycle(), NodeStatus::SENSOR_FAULT);
    EXPECT_EQ(node.getFaultCount(), 1);
}

TEST(TelemetryNodeTest, MqttFailure_IncrementsPendingMessages)
{
    MockSensor sensor;
    MockMqtt mqtt;
    MockActuator actuator;
    TelemetryNode node(sensor, mqtt, actuator, 35.0f, 3000);

    SensorReading r{25.0f, 50.0f, 500, true};
    EXPECT_CALL(sensor, read()).WillOnce(Return(r));
    EXPECT_CALL(actuator, setAlertState(false)).Times(1);
    EXPECT_CALL(mqtt, publish(_, _)).WillOnce(Return(false));

    EXPECT_EQ(node.runCycle(), NodeStatus::PUBLISH_FAILED);
    EXPECT_EQ(node.getPendingMessages(), 1);
}