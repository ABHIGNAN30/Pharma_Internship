#pragma once

// Wi-Fi connection, web server startup, and offline fallback.

static void initWiFi() {

Serial.printf("[Wi-Fi] Connecting to %s", ssid);

WiFi.mode(WIFI_STA);
WiFi.setSleep(false);

WiFi.begin(ssid, password);

unsigned long start = millis();

while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) { delay(300); Serial.print("."); }

Serial.println();



if (WiFi.status() == WL_CONNECTED) {

g_wifiConnected = startWebServer();
if (g_wifiConnected) {
  Serial.printf("[OK] Open http://%s/ in your browser.\n", WiFi.localIP().toString().c_str());
} else {
  Serial.println("[WARN] Web server unavailable — running offline with Serial + LEDs.");
}

} else {

Serial.println("[WARN] Wi-Fi timeout — running offline with Serial + LEDs.");

}

}
