#include "netconfig.h"
#include <WiFi.h>
#include <WiFiManager.h>

bool NetConfig::connect(int timeoutSec) {
    WiFiManager wm;

    wm.setConfigPortalTimeout(timeoutSec);
    
    wm.setConnectTimeout(15);

    Serial.println("[NetConfig] Trying to connect to Wi-Fi...");
    
    if (!wm.autoConnect("PaperColor_AP")) {
        Serial.println("[NetConfig] Network connection failed. Starting AP mode for configuration.");
        delay(3000);
        ESP.restart();
        return false;
    }

    Serial.println("[NetConfig] Wi-Fi connection successful!");
    Serial.print("[NetConfig] IP Address: ");
    Serial.println(WiFi.localIP());
    return true;
}