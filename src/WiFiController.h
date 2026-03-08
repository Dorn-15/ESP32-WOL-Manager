#pragma once

#include <Arduino.h>
#include <WiFi.h>

#include "ConfigStore.h"

enum class WiFiRunMode {
    Station,
    ProvisioningAP
};

class WiFiController {
public:
    WiFiController();

    WiFiRunMode begin(const String& ssid, const String& password, const RuntimeSettings& settings);
    bool tick(const RuntimeSettings& settings);

    WiFiRunMode mode() const;
    bool isStationMode() const;
    bool isConnected() const;

    String modeName() const;
    String activeSsid() const;
    IPAddress localIp() const;

private:
    WiFiRunMode mode_;
    String apSsid_;
    String stationSsid_;
    String stationPassword_;
    bool hasStationCredentials_;
    unsigned long lastRetryAttemptMs_;
    uint32_t retryIntervalMs_;
    uint32_t retryConnectTimeoutMs_;
    bool useStaticIp_;
    IPAddress staticIp_;
    IPAddress gatewayIp_;
    IPAddress subnetMask_;

    void startProvisioningAp();
    bool tryConnectStation(uint32_t timeoutMs);
    void updateStationNetworkConfig(const RuntimeSettings& settings);
};
