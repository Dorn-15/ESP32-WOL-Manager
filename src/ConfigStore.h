#pragma once

#include <Arduino.h>
#include <IPAddress.h>
#include <Preferences.h>

struct WolDevice {
    String name;
    IPAddress ip;
    uint8_t mac[6];
};

struct RuntimeSettings {
    IPAddress pingTargetIp = IPAddress(192, 168, 1, 1);
    uint32_t pingIntervalMs = 180000;
    uint8_t pingFailureThreshold = 3;
    uint8_t wolRetry = 3;
    uint16_t wolDelayMs = 60000;
    bool useStaticIp = true;
    IPAddress staticIp = IPAddress(192, 168, 4, 49);
    IPAddress gateway = IPAddress(192, 168, 4, 1);
    IPAddress subnet = IPAddress(255, 255, 252, 0);
};

class ConfigStore {
public:
    static const size_t kMaxDevices = 10;

    ConfigStore();

    bool begin();

    bool hasWifiCredentials() const;
    const String& wifiSsid() const;
    const String& wifiPassword() const;
    bool setWifiCredentials(const String& ssid, const String& password);
    void clearWifiCredentials();

    const RuntimeSettings& settings() const;
    bool updateSettings(const String& pingTargetIpStr,
                        uint32_t pingIntervalMs,
                        uint32_t pingFailureThreshold,
                        uint32_t wolRetry,
                        uint32_t wolDelayMs,
                        bool useStaticIp,
                        const String& staticIpStr,
                        const String& gatewayStr,
                        const String& subnetStr,
                        String& error);

    size_t deviceCount() const;
    const WolDevice& deviceAt(size_t index) const;
    bool addDevice(const String& name, const String& ipStr, const String& macStr, String& error);
    bool removeDevice(size_t index);

    String configAsJson() const;

    static bool parseMac(const String& macText, uint8_t outMac[6]);
    static String macToString(const uint8_t mac[6]);
    static String jsonEscape(const String& value);

private:
    Preferences prefs_;
    String wifiSsid_;
    String wifiPassword_;
    RuntimeSettings settings_;
    WolDevice devices_[kMaxDevices];
    size_t deviceCount_;

    void setDefaults();
    bool load();
    bool saveWifi();
    bool saveSettings();
    bool saveDevices();

    static bool parseIp(const String& ipText, IPAddress& outIp);
    static String makeDeviceKey(size_t index);
};


