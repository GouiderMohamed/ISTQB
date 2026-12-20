cmake_minimum_required(VERSION 3.14)
project(IoTTelemetryNode LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

# Charge GoogleTest / GoogleMock depuis GTexterne/googletest
add_subdirectory(GTexterne/googletest)

add_library(telemetry_core src/TelemetryNode.cpp)
target_include_directories(telemetry_core PUBLIC include)

add_executable(test_telemetry tests/test_telemetry.cpp)
target_link_libraries(test_telemetry
    PRIVATE
        telemetry_core
        gtest_main
        gmock_main
)

include(GoogleTest)
gtest_discover_tests(test_telemetry)