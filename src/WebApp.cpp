#include "WebApp.h"

#include <ESP.h>

#include "WebPages.h"

namespace {
bool tryParseUInt(const String& text, uint32_t& outValue) {
    String cleaned = text;
    cleaned.trim();
    if (cleaned.length() == 0) {
        return false;
    }

    for (size_t i = 0; i < cleaned.length(); ++i) {
        if (!isDigit(cleaned.charAt(i))) {
            return false;
        }
    }

    outValue = static_cast<uint32_t>(strtoul(cleaned.c_str(), nullptr, 10));
    return true;
}
}  // namespace

WebApp::WebApp(ConfigStore& config, WiFiController& wifi, WolNetworkService& wol)
    : server_(80),
      config_(config),
      wifi_(wifi),
      wol_(wol),
      restartPending_(false),
      restartAtMs_(0) {
}

void WebApp::begin() {
    registerRuntimeRoutes();

    server_.onNotFound([this](AsyncWebServerRequest* request) {
        sendResult(request, 404, false, "Route not found");
    });

    server_.begin();
}

void WebApp::loop() {
    if (restartPending_ && static_cast<int32_t>(millis() - restartAtMs_) >= 0) {
        delay(80);
        ESP.restart();
    }
}

void WebApp::registerSetupRoutes() {
    server_.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "text/html", kSetupHtml);
    });

    server_.on("/api/wifi", HTTP_POST, [this](AsyncWebServerRequest* request) {
        const String ssid = formValue(request, "ssid");
        const String password = formValue(request, "password");

        if (ssid.length() == 0) {
            sendResult(request, 400, false, "SSID is required");
            return;
        }

        config_.setWifiCredentials(ssid, password);
        sendResult(request, 200, true, "WiFi saved. Restarting");
        scheduleRestart();
    });

    server_.on("/api/restart", HTTP_POST, [this](AsyncWebServerRequest* request) {
        sendResult(request, 200, true, "Restart requested");
        scheduleRestart();
    });
}

void WebApp::registerRuntimeRoutes() {
    server_.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
        request->send(200, "text/html", kDashboardHtml);
    });

    server_.on("/api/config", HTTP_GET, [this](AsyncWebServerRequest* request) {
        request->send(200, "application/json", config_.configAsJson());
    });

    server_.on("/api/status", HTTP_GET, [this](AsyncWebServerRequest* request) {
        request->send(200, "application/json", wol_.statusAsJson(wifi_));
    });

    server_.on("/api/devices", HTTP_GET, [this](AsyncWebServerRequest* request) {
        request->send(200, "application/json", wol_.devicesAsJson(wifi_.isConnected()));
    });

    server_.on("/api/settings", HTTP_POST, [this](AsyncWebServerRequest* request) {
        const String pingIp = formValue(request, "ping_ip");
        const bool useStaticIp = formValue(request, "use_static") == "1";
        const String staticIp = formValue(request, "static_ip");
        const String gatewayIp = formValue(request, "gateway_ip");
        const String subnetMask = formValue(request, "subnet_mask");

        uint32_t pingInterval = 0;
        uint32_t failThreshold = 0;
        uint32_t wolRetry = 0;
        uint32_t wolDelay = 0;

        if (!tryParseUInt(formValue(request, "ping_interval"), pingInterval) ||
            !tryParseUInt(formValue(request, "fail_threshold"), failThreshold) ||
            !tryParseUInt(formValue(request, "wol_retry"), wolRetry) ||
            !tryParseUInt(formValue(request, "wol_delay"), wolDelay)) {
            sendResult(request, 400, false, "Invalid numeric field");
            return;
        }

        String error;
        if (!config_.updateSettings(pingIp,
                                    pingInterval,
                                    failThreshold,
                                    wolRetry,
                                    wolDelay,
                                    useStaticIp,
                                    staticIp,
                                    gatewayIp,
                                    subnetMask,
                                    error)) {
            sendResult(request, 400, false, error);
            return;
        }

        sendResult(request, 200, true, "Settings saved");
    });

    server_.on("/api/device/add", HTTP_POST, [this](AsyncWebServerRequest* request) {
        const String name = formValue(request, "name");
        const String ip = formValue(request, "ip");
        const String mac = formValue(request, "mac");

        String error;
        if (!config_.addDevice(name, ip, mac, error)) {
            sendResult(request, 400, false, error);
            return;
        }

        sendResult(request, 200, true, "Device added");
    });

    server_.on("/api/device/remove", HTTP_POST, [this](AsyncWebServerRequest* request) {
        uint32_t id = 0;
        if (!tryParseUInt(formValue(request, "id"), id)) {
            sendResult(request, 400, false, "Invalid device id");
            return;
        }

        if (!config_.removeDevice(id)) {
            sendResult(request, 404, false, "Device not found");
            return;
        }

        sendResult(request, 200, true, "Device removed");
    });

    server_.on("/api/wake", HTTP_POST, [this](AsyncWebServerRequest* request) {
        const String wakeAll = formValue(request, "all");

        if (wakeAll == "1") {
            wol_.wakeAll();
            sendResult(request, 200, true, "Wake sent to all devices");
            return;
        }

        uint32_t id = 0;
        if (!tryParseUInt(formValue(request, "id"), id)) {
            sendResult(request, 400, false, "Invalid device id");
            return;
        }

        if (!wol_.wakeOne(id)) {
            sendResult(request, 404, false, "Device not found or WiFi disconnected");
            return;
        }

        sendResult(request, 200, true, "Wake packet sent");
    });

    server_.on("/api/wifi", HTTP_POST, [this](AsyncWebServerRequest* request) {
        const String ssid = formValue(request, "ssid");
        const String password = formValue(request, "password");

        if (ssid.length() == 0) {
            sendResult(request, 400, false, "SSID is required");
            return;
        }

        config_.setWifiCredentials(ssid, password);
        sendResult(request, 200, true, "WiFi saved. Restarting");
        scheduleRestart();
    });

    server_.on("/api/restart", HTTP_POST, [this](AsyncWebServerRequest* request) {
        sendResult(request, 200, true, "Restart requested");
        scheduleRestart();
    });
}

void WebApp::scheduleRestart(uint32_t delayMs) {
    restartPending_ = true;
    restartAtMs_ = millis() + delayMs;
}

void WebApp::sendResult(AsyncWebServerRequest* request, int statusCode, bool ok, const String& message) const {
    String json;
    json.reserve(message.length() + 40);
    json += "{";
    json += "\"ok\":";
    json += ok ? "true" : "false";
    json += ",\"message\":\"";
    json += ConfigStore::jsonEscape(message);
    json += "\"}";

    request->send(statusCode, "application/json", json);
}

String WebApp::formValue(AsyncWebServerRequest* request, const char* name) {
    if (request->hasParam(name, true)) {
        return request->getParam(name, true)->value();
    }

    if (request->hasParam(name)) {
        return request->getParam(name)->value();
    }

    return "";
}



