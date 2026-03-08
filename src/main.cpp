#include <Arduino.h>

#include "ConfigStore.h"
#include "WebApp.h"
#include "WiFiController.h"
#include "WolNetworkService.h"

ConfigStore gConfig;
WiFiController gWifi;
WolNetworkService gWolService(gConfig);
WebApp gWeb(gConfig, gWifi, gWolService);
bool gWolUdpReady = false;

void setup() {
    Serial.begin(115200);
    delay(150);

    const bool configReady = gConfig.begin();
    if (!configReady) {
        Serial.println("Failed to init preferences, using defaults in RAM");
    }

    const WiFiRunMode mode = gWifi.begin(gConfig.wifiSsid(), gConfig.wifiPassword(), gConfig.settings());
    if (mode == WiFiRunMode::Station) {
        Serial.print("Connected to WiFi, IP: ");
        Serial.println(gWifi.localIp());
        gWolService.begin();
        gWolUdpReady = true;
    } else {
        Serial.print("Setup AP mode. SSID: ");
        Serial.println(gWifi.activeSsid());
        Serial.print("AP IP: ");
        Serial.println(gWifi.localIp());
    }

    gWeb.begin();
}

void loop() {
    if (gWifi.tick(gConfig.settings())) {
        Serial.print("Periodic reconnect succeeded, STA IP: ");
        Serial.println(gWifi.localIp());

        if (!gWolUdpReady) {
            gWolService.begin();
            gWolUdpReady = true;
        }

        gWolService.wakeAll();
    }

    gWolService.tick(gWifi.isConnected());
    gWeb.loop();
    delay(5);
}
