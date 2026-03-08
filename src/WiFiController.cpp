#include "WiFiController.h"

#include <ESP.h>

WiFiController::WiFiController()
    : mode_(WiFiRunMode::ProvisioningAP),
      apSsid_("ESP32-WOL-SETUP"),
      stationSsid_(""),
      stationPassword_(""),
      hasStationCredentials_(false),
      lastRetryAttemptMs_(0),
      retryIntervalMs_(30000),
      retryConnectTimeoutMs_(8000),
      useStaticIp_(false),
      staticIp_(192, 168, 1, 50),
      gatewayIp_(192, 168, 1, 1),
      subnetMask_(255, 255, 255, 0) {
}

WiFiRunMode WiFiController::begin(const String& ssid, const String& password, const RuntimeSettings& settings) {
    updateStationNetworkConfig(settings);

    stationSsid_ = ssid;
    stationSsid_.trim();
    stationPassword_ = password;
    hasStationCredentials_ = stationSsid_.length() > 0;

    if (!hasStationCredentials_) {
        startProvisioningAp();
        return mode_;
    }

    startProvisioningAp();
    // Trigger the first retry immediately in loop().
    lastRetryAttemptMs_ = millis() - retryIntervalMs_;
    return mode_;
}

bool WiFiController::tick(const RuntimeSettings& settings) {
    updateStationNetworkConfig(settings);

    if (mode_ != WiFiRunMode::ProvisioningAP || !hasStationCredentials_) {
        return false;
    }

    if ((millis() - lastRetryAttemptMs_) < retryIntervalMs_) {
        return false;
    }

    lastRetryAttemptMs_ = millis();

    if (tryConnectStation(retryConnectTimeoutMs_)) {
        return true;
    }

    return false;
}

WiFiRunMode WiFiController::mode() const {
    return mode_;
}

bool WiFiController::isStationMode() const {
    return mode_ == WiFiRunMode::Station;
}

bool WiFiController::isConnected() const {
    return mode_ == WiFiRunMode::Station && WiFi.status() == WL_CONNECTED;
}

String WiFiController::modeName() const {
    return mode_ == WiFiRunMode::Station ? "station" : "setup_ap";
}

String WiFiController::activeSsid() const {
    if (mode_ == WiFiRunMode::Station) {
        return WiFi.SSID();
    }

    return apSsid_;
}

IPAddress WiFiController::localIp() const {
    if (mode_ == WiFiRunMode::Station) {
        return WiFi.localIP();
    }

    return WiFi.softAPIP();
}

void WiFiController::startProvisioningAp() {
    WiFi.disconnect(true, true);
    delay(100);

    WiFi.mode(WIFI_AP);
    WiFi.softAPConfig(IPAddress(192, 168, 1, 1), IPAddress(192, 168, 1, 1), IPAddress(255, 255, 255, 0));

    uint32_t suffix = static_cast<uint32_t>(ESP.getEfuseMac() & 0xFFFF);
    apSsid_ = "ESP32-WOL-SETUP-" + String(suffix, HEX);
    apSsid_.toUpperCase();

    WiFi.softAP(apSsid_.c_str());
    mode_ = WiFiRunMode::ProvisioningAP;
}

bool WiFiController::tryConnectStation(uint32_t timeoutMs) {
    if (mode_ == WiFiRunMode::ProvisioningAP) {
        WiFi.mode(WIFI_AP_STA);
    } else {
        WiFi.mode(WIFI_STA);
    }

    WiFi.setAutoReconnect(true);
    if (useStaticIp_) {
        WiFi.config(staticIp_, gatewayIp_, subnetMask_);
    } else {
        WiFi.config(IPAddress(0, 0, 0, 0), IPAddress(0, 0, 0, 0), IPAddress(0, 0, 0, 0));
    }

    WiFi.disconnect(false, false);
    WiFi.begin(stationSsid_.c_str(), stationPassword_.c_str());

    const unsigned long startedAt = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - startedAt) < timeoutMs) {
        delay(250);
    }

    if (WiFi.status() == WL_CONNECTED) {
        mode_ = WiFiRunMode::Station;
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_STA);
        return true;
    }

    return false;
}

void WiFiController::updateStationNetworkConfig(const RuntimeSettings& settings) {
    useStaticIp_ = settings.useStaticIp;
    staticIp_ = settings.staticIp;
    gatewayIp_ = settings.gateway;
    subnetMask_ = settings.subnet;
}
