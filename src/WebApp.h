#pragma once

#include <Arduino.h>
#include <ESPAsyncWebServer.h>

#include "ConfigStore.h"
#include "WiFiController.h"
#include "WolNetworkService.h"

class WebApp {
public:
    WebApp(ConfigStore& config, WiFiController& wifi, WolNetworkService& wol);

    void begin();
    void loop();

private:
    AsyncWebServer server_;

    ConfigStore& config_;
    WiFiController& wifi_;
    WolNetworkService& wol_;

    bool restartPending_;
    unsigned long restartAtMs_;

    void registerSetupRoutes();
    void registerRuntimeRoutes();

    void scheduleRestart(uint32_t delayMs = 1200);
    void sendResult(AsyncWebServerRequest* request, int statusCode, bool ok, const String& message) const;

    static String formValue(AsyncWebServerRequest* request, const char* name);
};
