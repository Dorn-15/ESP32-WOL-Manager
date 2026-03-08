#include "ConfigStore.h"

#include <cstring>

namespace {
const char* kPrefsNamespace = "wolcfg";
const char* kKeySsid = "ssid";
const char* kKeyPassword = "pwd";
const char* kKeyPingTarget = "pingip";
const char* kKeyPingInterval = "pingint";
const char* kKeyFailThreshold = "failth";
const char* kKeyWolRetry = "wolret";
const char* kKeyWolDelay = "woldly";
const char* kKeyUseStaticIp = "staen";
const char* kKeyStaticIp = "staip";
const char* kKeyGateway = "stagw";
const char* kKeySubnet = "stamsk";
const char* kKeyDeviceCount = "devcnt";

uint32_t clampU32(uint32_t value, uint32_t minValue, uint32_t maxValue) {
    if (value < minValue) {
        return minValue;
    }
    if (value > maxValue) {
        return maxValue;
    }
    return value;
}

uint8_t clampU8(uint8_t value, uint8_t minValue, uint8_t maxValue) {
    if (value < minValue) {
        return minValue;
    }
    if (value > maxValue) {
        return maxValue;
    }
    return value;
}

String sanitizedName(const String& source) {
    String out = source;
    out.trim();
    out.replace("|", " ");
    if (out.length() == 0) {
        out = "Device";
    }
    return out;
}
}  // namespace

ConfigStore::ConfigStore() : deviceCount_(0) {
    setDefaults();
}

bool ConfigStore::begin() {
    setDefaults();

    if (!prefs_.begin(kPrefsNamespace, false)) {
        return false;
    }

    return load();
}

void ConfigStore::setDefaults() {
    wifiSsid_ = "";
    wifiPassword_ = "";
    settings_ = RuntimeSettings();

    deviceCount_ = 0;
    for (size_t i = 0; i < kMaxDevices; ++i) {
        devices_[i].name = "";
        devices_[i].ip = IPAddress(0, 0, 0, 0);
        std::memset(devices_[i].mac, 0, sizeof(devices_[i].mac));
    }
}

bool ConfigStore::load() {
    wifiSsid_ = prefs_.getString(kKeySsid, "");
    wifiPassword_ = prefs_.getString(kKeyPassword, "");

    String pingTarget = prefs_.getString(kKeyPingTarget, settings_.pingTargetIp.toString());
    IPAddress parsedIp;
    if (parseIp(pingTarget, parsedIp)) {
        settings_.pingTargetIp = parsedIp;
    }

    settings_.pingIntervalMs = clampU32(prefs_.getULong(kKeyPingInterval, settings_.pingIntervalMs), 1000, 600000);
    settings_.pingFailureThreshold = clampU8(prefs_.getUChar(kKeyFailThreshold, settings_.pingFailureThreshold), 1, 20);
    settings_.wolRetry = clampU8(prefs_.getUChar(kKeyWolRetry, settings_.wolRetry), 1, 20);
    settings_.wolDelayMs = static_cast<uint16_t>(clampU32(prefs_.getUShort(kKeyWolDelay, settings_.wolDelayMs), 100, 60000));
    settings_.useStaticIp = prefs_.getUChar(kKeyUseStaticIp, settings_.useStaticIp ? 1 : 0) == 1;

    String staticIpText = prefs_.getString(kKeyStaticIp, settings_.staticIp.toString());
    if (parseIp(staticIpText, parsedIp)) {
        settings_.staticIp = parsedIp;
    }

    String gatewayText = prefs_.getString(kKeyGateway, settings_.gateway.toString());
    if (parseIp(gatewayText, parsedIp)) {
        settings_.gateway = parsedIp;
    }

    String subnetText = prefs_.getString(kKeySubnet, settings_.subnet.toString());
    if (parseIp(subnetText, parsedIp)) {
        settings_.subnet = parsedIp;
    }

    uint8_t storedCount = prefs_.getUChar(kKeyDeviceCount, 0);
    deviceCount_ = 0;

    for (size_t i = 0; i < storedCount && i < kMaxDevices; ++i) {
        String raw = prefs_.getString(makeDeviceKey(i).c_str(), "");
        if (raw.length() == 0) {
            continue;
        }

        int firstSep = raw.indexOf('|');
        int secondSep = raw.indexOf('|', firstSep + 1);

        if (firstSep < 0 || secondSep < 0) {
            continue;
        }

        String name = raw.substring(0, firstSep);
        String ipText = raw.substring(firstSep + 1, secondSep);
        String macText = raw.substring(secondSep + 1);

        IPAddress ip;
        uint8_t mac[6];
        if (!parseIp(ipText, ip) || !parseMac(macText, mac)) {
            continue;
        }

        devices_[deviceCount_].name = sanitizedName(name);
        devices_[deviceCount_].ip = ip;
        std::memcpy(devices_[deviceCount_].mac, mac, sizeof(mac));
        ++deviceCount_;
    }

    return true;
}

bool ConfigStore::hasWifiCredentials() const {
    return wifiSsid_.length() > 0;
}

const String& ConfigStore::wifiSsid() const {
    return wifiSsid_;
}

const String& ConfigStore::wifiPassword() const {
    return wifiPassword_;
}

bool ConfigStore::setWifiCredentials(const String& ssid, const String& password) {
    String trimmedSsid = ssid;
    trimmedSsid.trim();

    wifiSsid_ = trimmedSsid;
    wifiPassword_ = password;

    return saveWifi();
}

void ConfigStore::clearWifiCredentials() {
    wifiSsid_ = "";
    wifiPassword_ = "";
    saveWifi();
}

const RuntimeSettings& ConfigStore::settings() const {
    return settings_;
}

bool ConfigStore::updateSettings(const String& pingTargetIpStr,
                                 uint32_t pingIntervalMs,
                                 uint32_t pingFailureThreshold,
                                 uint32_t wolRetry,
                                 uint32_t wolDelayMs,
                                 bool useStaticIp,
                                 const String& staticIpStr,
                                 const String& gatewayStr,
                                 const String& subnetStr,
                                 String& error) {
    IPAddress targetIp;
    if (!parseIp(pingTargetIpStr, targetIp)) {
        error = "Invalid ping target IP";
        return false;
    }

    if (pingIntervalMs < 1000 || pingIntervalMs > 600000) {
        error = "Ping interval must be between 1000 and 600000 ms";
        return false;
    }

    if (pingFailureThreshold < 1 || pingFailureThreshold > 20) {
        error = "Failure threshold must be between 1 and 20";
        return false;
    }

    if (wolRetry < 1 || wolRetry > 20) {
        error = "WOL retry must be between 1 and 20";
        return false;
    }

    if (wolDelayMs < 100 || wolDelayMs > 60000) {
        error = "WOL delay must be between 100 and 60000 ms";
        return false;
    }

    IPAddress staticIp;
    IPAddress gateway;
    IPAddress subnet;

    if (useStaticIp) {
        if (!parseIp(staticIpStr, staticIp)) {
            error = "Invalid static IP";
            return false;
        }

        if (!parseIp(gatewayStr, gateway)) {
            error = "Invalid gateway IP";
            return false;
        }

        if (!parseIp(subnetStr, subnet)) {
            error = "Invalid subnet mask";
            return false;
        }
    } else {
        staticIp = settings_.staticIp;
        gateway = settings_.gateway;
        subnet = settings_.subnet;
    }

    settings_.pingTargetIp = targetIp;
    settings_.pingIntervalMs = pingIntervalMs;
    settings_.pingFailureThreshold = static_cast<uint8_t>(pingFailureThreshold);
    settings_.wolRetry = static_cast<uint8_t>(wolRetry);
    settings_.wolDelayMs = static_cast<uint16_t>(wolDelayMs);
    settings_.useStaticIp = useStaticIp;
    settings_.staticIp = staticIp;
    settings_.gateway = gateway;
    settings_.subnet = subnet;

    return saveSettings();
}

size_t ConfigStore::deviceCount() const {
    return deviceCount_;
}

const WolDevice& ConfigStore::deviceAt(size_t index) const {
    return devices_[index];
}

bool ConfigStore::addDevice(const String& name, const String& ipStr, const String& macStr, String& error) {
    if (deviceCount_ >= kMaxDevices) {
        error = "Device list is full";
        return false;
    }

    IPAddress parsedIp;
    if (!parseIp(ipStr, parsedIp)) {
        error = "Invalid device IP";
        return false;
    }

    uint8_t parsedMac[6];
    if (!parseMac(macStr, parsedMac)) {
        error = "Invalid MAC format";
        return false;
    }

    for (size_t i = 0; i < deviceCount_; ++i) {
        if (devices_[i].ip == parsedIp) {
            error = "Device IP already exists";
            return false;
        }
    }

    String finalName = sanitizedName(name);
    if (finalName == "Device") {
        finalName = "Device " + String(deviceCount_ + 1);
    }

    devices_[deviceCount_].name = finalName;
    devices_[deviceCount_].ip = parsedIp;
    std::memcpy(devices_[deviceCount_].mac, parsedMac, sizeof(parsedMac));
    ++deviceCount_;

    return saveDevices();
}

bool ConfigStore::removeDevice(size_t index) {
    if (index >= deviceCount_) {
        return false;
    }

    for (size_t i = index; i + 1 < deviceCount_; ++i) {
        devices_[i] = devices_[i + 1];
    }

    --deviceCount_;
    devices_[deviceCount_].name = "";
    devices_[deviceCount_].ip = IPAddress(0, 0, 0, 0);
    std::memset(devices_[deviceCount_].mac, 0, sizeof(devices_[deviceCount_].mac));

    return saveDevices();
}

bool ConfigStore::saveWifi() {
    prefs_.putString(kKeySsid, wifiSsid_);
    prefs_.putString(kKeyPassword, wifiPassword_);
    return true;
}

bool ConfigStore::saveSettings() {
    prefs_.putString(kKeyPingTarget, settings_.pingTargetIp.toString());
    prefs_.putULong(kKeyPingInterval, settings_.pingIntervalMs);
    prefs_.putUChar(kKeyFailThreshold, settings_.pingFailureThreshold);
    prefs_.putUChar(kKeyWolRetry, settings_.wolRetry);
    prefs_.putUShort(kKeyWolDelay, settings_.wolDelayMs);
    prefs_.putUChar(kKeyUseStaticIp, settings_.useStaticIp ? 1 : 0);
    prefs_.putString(kKeyStaticIp, settings_.staticIp.toString());
    prefs_.putString(kKeyGateway, settings_.gateway.toString());
    prefs_.putString(kKeySubnet, settings_.subnet.toString());
    return true;
}

bool ConfigStore::saveDevices() {
    prefs_.putUChar(kKeyDeviceCount, static_cast<uint8_t>(deviceCount_));

    for (size_t i = 0; i < kMaxDevices; ++i) {
        String key = makeDeviceKey(i);

        if (i < deviceCount_) {
            String payload;
            payload.reserve(80);
            payload += sanitizedName(devices_[i].name);
            payload += "|";
            payload += devices_[i].ip.toString();
            payload += "|";
            payload += macToString(devices_[i].mac);
            prefs_.putString(key.c_str(), payload);
        } else {
            prefs_.remove(key.c_str());
        }
    }

    return true;
}

String ConfigStore::makeDeviceKey(size_t index) {
    return "dev" + String(index);
}

bool ConfigStore::parseIp(const String& ipText, IPAddress& outIp) {
    String cleaned = ipText;
    cleaned.trim();
    return outIp.fromString(cleaned);
}

bool ConfigStore::parseMac(const String& macText, uint8_t outMac[6]) {
    String cleaned = macText;
    cleaned.trim();
    cleaned.replace("-", ":");

    int start = 0;
    for (int i = 0; i < 6; ++i) {
        int end = cleaned.indexOf(':', start);
        String token;

        if (i < 5) {
            if (end < 0) {
                return false;
            }
            token = cleaned.substring(start, end);
            start = end + 1;
        } else {
            token = cleaned.substring(start);
        }

        token.trim();
        if (token.length() != 2) {
            return false;
        }

        char* parseEnd = nullptr;
        long parsed = strtol(token.c_str(), &parseEnd, 16);
        if (parseEnd == token.c_str() || *parseEnd != '\0' || parsed < 0 || parsed > 255) {
            return false;
        }

        outMac[i] = static_cast<uint8_t>(parsed);
    }

    return true;
}

String ConfigStore::macToString(const uint8_t mac[6]) {
    char buffer[18];
    snprintf(buffer,
             sizeof(buffer),
             "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0],
             mac[1],
             mac[2],
             mac[3],
             mac[4],
             mac[5]);
    return String(buffer);
}

String ConfigStore::jsonEscape(const String& value) {
    String escaped;
    escaped.reserve(value.length() + 8);

    for (size_t i = 0; i < value.length(); ++i) {
        const char c = value.charAt(i);
        switch (c) {
            case '\\':
                escaped += "\\\\";
                break;
            case '"':
                escaped += "\\\"";
                break;
            case '\n':
                escaped += "\\n";
                break;
            case '\r':
                escaped += "\\r";
                break;
            case '\t':
                escaped += "\\t";
                break;
            default:
                escaped += c;
                break;
        }
    }

    return escaped;
}

String ConfigStore::configAsJson() const {
    String json;
    json.reserve(1024);

    json += "{";

    json += "\"wifi\":{";
    json += "\"configured\":";
    json += hasWifiCredentials() ? "true" : "false";
    json += ",\"ssid\":\"";
    json += jsonEscape(wifiSsid_);
    json += "\"},";

    json += "\"settings\":{";
    json += "\"pingTargetIp\":\"";
    json += settings_.pingTargetIp.toString();
    json += "\",";
    json += "\"pingIntervalMs\":";
    json += String(settings_.pingIntervalMs);
    json += ",\"pingFailureThreshold\":";
    json += String(settings_.pingFailureThreshold);
    json += ",\"wolRetry\":";
    json += String(settings_.wolRetry);
    json += ",\"wolDelayMs\":";
    json += String(settings_.wolDelayMs);
    json += ",\"useStaticIp\":";
    json += settings_.useStaticIp ? "true" : "false";
    json += ",\"staticIp\":\"";
    json += settings_.staticIp.toString();
    json += "\",\"gateway\":\"";
    json += settings_.gateway.toString();
    json += "\",\"subnet\":\"";
    json += settings_.subnet.toString();
    json += "\"";
    json += "},";

    json += "\"devices\":[";
    for (size_t i = 0; i < deviceCount_; ++i) {
        json += "{";
        json += "\"id\":" + String(i) + ",";
        json += "\"name\":\"" + jsonEscape(devices_[i].name) + "\",";
        json += "\"ip\":\"" + devices_[i].ip.toString() + "\",";
        json += "\"mac\":\"" + macToString(devices_[i].mac) + "\"";
        json += "}";

        if (i + 1 < deviceCount_) {
            json += ",";
        }
    }
    json += "]";

    json += "}";

    return json;
}


