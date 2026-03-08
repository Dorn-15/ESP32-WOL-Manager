#include "WolNetworkService.h"

#include <cstring>

WolNetworkService::WolNetworkService(ConfigStore& config)
    : config_(config),
      pingIndex_(0),
      networkState_(false),
      consecutiveFails_(0),
      lastPingMs_(0) {
    for (size_t i = 0; i < kHistorySize; ++i) {
        pingHistory_[i] = false;
    }
}

void WolNetworkService::begin() {
    udp_.begin(9);
}

void WolNetworkService::tick(bool wifiConnected) {
    if (!wifiConnected) {
        networkState_ = false;
        consecutiveFails_ = 0;
        return;
    }

    const RuntimeSettings& runtime = config_.settings();
    const uint32_t interval = runtime.pingIntervalMs < 1000 ? 1000 : runtime.pingIntervalMs;

    if ((millis() - lastPingMs_) < interval) {
        return;
    }

    lastPingMs_ = millis();

    const bool previousState = networkState_;
    const bool pingOk = pingHost(runtime.pingTargetIp);

    addHistory(pingOk);

    if (pingOk) {
        consecutiveFails_ = 0;
        networkState_ = true;
    } else {
        if (consecutiveFails_ < 255) {
            ++consecutiveFails_;
        }

        if (consecutiveFails_ >= runtime.pingFailureThreshold) {
            networkState_ = false;
        }
    }

    if (!previousState && networkState_) {
        wakeAll();
    }
}

bool WolNetworkService::networkState() const {
    return networkState_;
}

uint8_t WolNetworkService::consecutiveFails() const {
    return consecutiveFails_;
}

String WolNetworkService::pingHistoryAsJson() const {
    String json;
    json.reserve(kHistorySize * 6 + 2);

    json += "[";
    for (size_t i = 0; i < kHistorySize; ++i) {
        const size_t idx = (pingIndex_ + i) % kHistorySize;
        json += pingHistory_[idx] ? "true" : "false";

        if (i + 1 < kHistorySize) {
            json += ",";
        }
    }
    json += "]";

    return json;
}

String WolNetworkService::statusAsJson(const WiFiController& wifi) const {
    String json;
    json.reserve(256);

    json += "{";
    json += "\"networkState\":";
    json += networkState_ ? "true" : "false";
    json += ",\"consecutiveFails\":" + String(consecutiveFails_);
    json += ",\"pingHistory\":" + pingHistoryAsJson();
    json += ",\"wifiMode\":\"" + wifi.modeName() + "\"";
    json += ",\"ssid\":\"" + ConfigStore::jsonEscape(wifi.activeSsid()) + "\"";
    json += ",\"ip\":\"" + wifi.localIp().toString() + "\"";
    json += ",\"targetIp\":\"" + config_.settings().pingTargetIp.toString() + "\"";
    json += "}";

    return json;
}

String WolNetworkService::devicesAsJson(bool wifiConnected) const {
    String json;
    json.reserve(1024);

    json += "[";

    for (size_t i = 0; i < config_.deviceCount(); ++i) {
        const WolDevice& device = config_.deviceAt(i);
        const bool up = wifiConnected ? pingHost(device.ip) : false;

        json += "{";
        json += "\"id\":" + String(i) + ",";
        json += "\"name\":\"" + ConfigStore::jsonEscape(device.name) + "\",";
        json += "\"ip\":\"" + device.ip.toString() + "\",";
        json += "\"mac\":\"" + ConfigStore::macToString(device.mac) + "\",";
        json += "\"state\":\"";
        json += up ? "up" : "down";
        json += "\"";
        json += "}";

        if (i + 1 < config_.deviceCount()) {
            json += ",";
        }
    }

    json += "]";

    return json;
}

void WolNetworkService::wakeAll() {
    if (WiFi.status() != WL_CONNECTED) {
        return;
    }

    const RuntimeSettings& runtime = config_.settings();

    for (uint8_t retry = 0; retry < runtime.wolRetry; ++retry) {
        for (size_t i = 0; i < config_.deviceCount(); ++i) {
            sendMagicPacket(config_.deviceAt(i).mac);
        }

        if (retry + 1 < runtime.wolRetry) {
            delay(runtime.wolDelayMs);
        }
    }
}

bool WolNetworkService::wakeOne(size_t index) {
    if (WiFi.status() != WL_CONNECTED || index >= config_.deviceCount()) {
        return false;
    }

    sendMagicPacket(config_.deviceAt(index).mac);
    return true;
}

void WolNetworkService::addHistory(bool success) {
    pingHistory_[pingIndex_] = success;
    pingIndex_ = (pingIndex_ + 1) % kHistorySize;
}

bool WolNetworkService::pingHost(const IPAddress& ip) const {
    WiFiClient client;
    const bool connected = client.connect(ip, 80, 700);
    if (connected) {
        client.stop();
    }
    return connected;
}

IPAddress WolNetworkService::broadcastAddress() const {
    const IPAddress localIp = WiFi.localIP();
    const IPAddress subnet = WiFi.subnetMask();

    if (localIp == IPAddress(0, 0, 0, 0) || subnet == IPAddress(0, 0, 0, 0)) {
        return IPAddress(255, 255, 255, 255);
    }

    IPAddress broadcast;
    for (int i = 0; i < 4; ++i) {
        broadcast[i] = static_cast<uint8_t>(localIp[i] | static_cast<uint8_t>(~subnet[i]));
    }

    return broadcast;
}

void WolNetworkService::sendMagicPacket(const uint8_t mac[6]) {
    uint8_t packet[102];

    for (int i = 0; i < 6; ++i) {
        packet[i] = 0xFF;
    }

    for (int i = 1; i <= 16; ++i) {
        std::memcpy(&packet[i * 6], mac, 6);
    }

    udp_.beginPacket(broadcastAddress(), 9);
    udp_.write(packet, sizeof(packet));
    udp_.endPacket();
}
