#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>

#include "ConfigStore.h"
#include "WiFiController.h"

class WolNetworkService {
public:
    explicit WolNetworkService(ConfigStore& config);

    void begin();
    void tick(bool wifiConnected);

    bool networkState() const;
    uint8_t consecutiveFails() const;

    String pingHistoryAsJson() const;
    String statusAsJson(const WiFiController& wifi) const;
    String devicesAsJson(bool wifiConnected) const;

    void wakeAll();
    bool wakeOne(size_t index);

private:
    static const size_t kHistorySize = 20;

    ConfigStore& config_;
    WiFiUDP udp_;

    bool pingHistory_[kHistorySize];
    size_t pingIndex_;
    bool networkState_;
    uint8_t consecutiveFails_;
    unsigned long lastPingMs_;

    void addHistory(bool success);
    bool pingHost(const IPAddress& ip) const;
    IPAddress broadcastAddress() const;
    void sendMagicPacket(const uint8_t mac[6]);
};
