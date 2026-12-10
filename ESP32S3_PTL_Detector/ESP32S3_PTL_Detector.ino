/*

============================================================================
ESP32-S3-WROOM-1 (N16R8) — PTL No (A–F) Detector v3.3
- Black PTL No on the left and a color-matched A–F on the right
- Vertical alignment guide in the live preview
============================================================================
*/



#include <Arduino.h>

#include <WiFi.h>

#include "esp_http_server.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

#include "esp_camera.h"

#include "img_converters.h"
#include "jpeg_decoder.h"

// Arduino builds these headers with this sketch. Keep the folder together when opening or uploading.
// Start with Config.h for camera/detector settings and WiFiSettings.h for the network.
#include "Config.h"
#include "WiFiSettings.h"
#include "Globals.h"
#include "ShapeTemplates.h"
#include "LedOutput.h"
#include "LivePreview.h"
#include "PtlDetector.h"
#include "WebServer.h"
#include "Camera.h"
#include "WiFiConnection.h"

#if PTL_TFT_ENABLED
#include "TftDisplay.h"
#endif

void setup() {

Serial.begin(115200);

delay(800);

Serial.println("\n=== ESP32-S3 PTL Detector v3.3 Starting ===");



#if PTL_TFT_ENABLED
PtlTft::begin();
#else
pinMode(ONBOARD_LED_PIN, OUTPUT);

digitalWrite(ONBOARD_LED_PIN, LOW);
#endif

for (int i = 0; i < 6; i++) pinMode(LED_PINS[i], OUTPUT);

setLedOutputs(-1);



if (!psramFound()) {

Serial.println("[ERROR] PSRAM not detected! Set Tools -> PSRAM -> OPI PSRAM.");

while (true) delay(1000);

}



g_r = (uint8_t*) ps_malloc(IMG_PIXELS * sizeof(uint8_t));

g_g = (uint8_t*) ps_malloc(IMG_PIXELS * sizeof(uint8_t));

g_b = (uint8_t*) ps_malloc(IMG_PIXELS * sizeof(uint8_t));

g_whiteMask = (uint8_t*) ps_malloc(IMG_PIXELS * sizeof(uint8_t));

g_cWhiteVis = (uint8_t*) ps_malloc(C_PIXELS * sizeof(uint8_t));

g_inkMask = (uint8_t*) ps_malloc(IMG_PIXELS * sizeof(uint8_t));

g_inkId = (uint16_t*) ps_malloc(IMG_PIXELS * sizeof(uint16_t));

g_queue = (int32_t*) ps_malloc(IMG_PIXELS * sizeof(int32_t));

g_previewBuf = (uint8_t*) ps_malloc(FRAME_BYTES);
g_frameBuf = (uint8_t*) ps_malloc(FRAME_BYTES);



if (!g_r || !g_g || !g_b || !g_whiteMask || !g_cWhiteVis ||

!g_inkMask || !g_inkId || !g_queue || !g_previewBuf || !g_frameBuf) {

Serial.println("[ERROR] PSRAM allocation failed!");

while (true) delay(1000);

}

g_previewJpeg = static_cast<uint8_t*>(ps_malloc(CAMERA_JPEG_BYTES));
g_frameJpeg = static_cast<uint8_t*>(ps_malloc(CAMERA_JPEG_BYTES));
if (!g_previewJpeg || !g_frameJpeg) {
  free(g_previewJpeg);
  free(g_frameJpeg);
  g_previewJpeg = g_frameJpeg = nullptr;
}

memset(g_previewBuf, 0, FRAME_BYTES);
drawPtlGuide(g_previewBuf);

memset(&g_lastRes, 0, sizeof(g_lastRes));

g_lastRes.ptlIdx = -1;



if (!initCamera()) {
  Serial.println("[ERROR] Check camera ribbon and restart.");
#if PTL_TFT_ENABLED
  PtlTft::showMessage(PtlTft::View::Unavailable, "Check camera ribbon");
#endif
  while (true) delay(1000);
}



#if PTL_TFT_ENABLED && PTL_TFT_OFFLINE_ONLY
WiFi.mode(WIFI_OFF);
#else
initWiFi();
#endif

Serial.println("Serial commands: s = Start/Stop | d = debug | h = show IP");

Serial.println("[STATE] NO PTL DETECTED | ALL LEDs = OFF");

}



void loop() {

if (g_wifiConnected) {
  CameraControl control;
  for (int i = 0; i < CAMERA_CONTROL_QUEUE_SIZE && xQueueReceive(g_cameraControls, &control, 0) == pdPASS; ++i) {
    applyCameraControl(control);
  }
}



while (Serial.available()) {

char c = (char)Serial.read();

if (c == 's' || c == 'S') setCameraRunning(!g_camRunning);

else if (c == 'd' || c == 'D') { g_verboseDebug = !g_verboseDebug; Serial.printf("[CMD] Debug = %s\n", g_verboseDebug ? "ON" : "OFF"); }

else if (c == 'h' || c == 'H') { if (g_wifiConnected) Serial.printf("Web UI: http://%s/\n", WiFi.localIP().toString().c_str()); }

}



if (!g_camRunning) {
#if PTL_TFT_ENABLED
  PtlTft::showMessage(PtlTft::View::Stopped, "Camera stopped");
#endif
  delay(25);
  return;
}



unsigned long t0 = millis();

if (!captureRgb565(g_frameBuf)) {
  g_lastRes = DetectResult{};
  g_lastRes.ptlIdx = -1;
  snprintf(g_lastRes.diag, sizeof(g_lastRes.diag), "Camera frame unavailable");
  g_lastFrameMs = millis() - t0;
  updatePtlState(g_lastRes);
  publishPreview(false);
#if PTL_TFT_ENABLED
  PtlTft::showMessage(PtlTft::View::Unavailable, "Camera frame unavailable", g_activePTL);
#endif
  delay(40);
  return;
}

DetectResult res = detectPTL(g_frameBuf);
if (res.bw > 0) {
  drawBoxRGB565(g_frameBuf, res.bx, res.by, res.bw, res.bh, 0x07, 0xE0);
}
if (res.px1 > res.px0) {
  drawBoxRGB565(g_frameBuf, res.px0, res.py0, res.px1 - res.px0, res.py1 - res.py0, 0x07, 0xFF);
}
drawPtlGuide(g_frameBuf);



g_lastRes = res;

g_lastFrameMs = millis() - t0;



updatePtlState(res);
#if PTL_TFT_ENABLED
// The web preview swaps the two frame buffers. Keep the just-drawn frame
// for the TFT, including when the sketch is running without a network.
const uint8_t* tftFrame = g_frameBuf;
#endif
publishPreview(true);
#if PTL_TFT_ENABLED
PtlTft::update(tftFrame, res, g_activePTL);
#endif

unsigned long now = millis();

if (g_verboseDebug) {

Serial.printf("[DBG] %s | white=%d | %lu ms\n", res.diag, res.whiteCount, g_lastFrameMs);

} else if (now - g_lastHeartbeatMs >= 2000) {

g_lastHeartbeatMs = now;

if (g_activePTL >= 0) {

Serial.printf("[STATUS] Holding PTL %c -> LED %d ON (%lu ms)\n",

PTL_LETTERS[g_activePTL], g_activePTL + 1, g_lastFrameMs);

} else {

Serial.printf("[STATUS] Watching... ALL LEDs OFF | %s (%lu ms)\n", res.diag, g_lastFrameMs);

}

}



delay(10);

}
