#include <WiFi.h>
#include <ota_update.h>
#include "ota_config.h"

constexpr char wifiSsid[] = "WIFI_SSID";
constexpr char wifiPassword[] = "WIFI_PASSWORD";

void setup() {
    Serial.begin(115200);
    if (!hasOtaKey) {
        Serial.println("OTA public key missing. Run pio run -t ota-key and rebuild.");
        return;
    }
    WiFi.begin(wifiSsid, wifiPassword);
    if (WiFi.waitForConnectResult() != WL_CONNECTED || !OtaUpdate::begin()) {
        Serial.println("OTA initialization failed");
        return;
    }

    const uint32_t published = OtaUpdate::quickCheck(otaLatestVersionUrl, firmwareVersion);
    OtaUpdate::ReleaseDetails release;
    if (published == 0 ||
        !OtaUpdate::getReleaseDetails(otaUrl, firmwareVersion, published, release)) {
        return;
    }

    Serial.printf("Firmware %lu available. Send U to install.\n",
                  static_cast<unsigned long>(release.version));
    if (!release.title.isEmpty()) {
        Serial.println(release.title);
    }
    if (!release.notes.isEmpty()) {
        Serial.println(release.notes);
    }
    const uint32_t started = millis();
    while (millis() - started < 30000) {
        if (Serial.read() == 'U') {
            if (OtaUpdate::installUpdate(release, firmwareVersion, otaPublicKey)) {
                ESP.restart();
            }
            return;
        }
        delay(20);
    }
}

void loop() {
    delay(1000);
}
