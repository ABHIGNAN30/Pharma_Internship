#pragma once

// Preview publishing, camera start/stop, and alignment guides.

static void publishPreview(bool newFrame) {
  if (!g_previewMutex) return;

  xSemaphoreTake(g_previewMutex, portMAX_DELAY);
  if (newFrame) {
    uint8_t* previous = g_previewBuf;
    g_previewBuf = g_frameBuf;
    g_frameBuf = previous;
    previous = g_previewJpeg;
    g_previewJpeg = g_frameJpeg;
    g_frameJpeg = previous;
    g_preview.jpegLen = g_frameJpegLen;
    ++g_preview.frameId;
  }
  g_preview.result = g_lastRes;
  g_preview.frameMs = g_lastFrameMs;
  g_preview.active = g_activePTL;
  g_preview.running = g_camRunning;
  g_preview.ready = newFrame;
  xSemaphoreGive(g_previewMutex);
}

static void setCameraRunning(bool run) {

if (g_camRunning == run) return;

g_camRunning = run;

if (!g_camRunning) {

setActivePTL(-1);
g_pendingPTL = -1;

g_pendingCount = 0;

snprintf(g_lastRes.diag, sizeof(g_lastRes.diag), "Camera stopped");

Serial.println(">>> [CAMERA] STOPPED — ALL LEDs OFF (Serial monitor paused)");

} else {

g_lastHeartbeatMs = millis();

Serial.println(">>> [CAMERA] STARTED — Detection & Serial monitor active");

}

publishPreview(false);
}



static void drawBoxRGB565(uint8_t* buf, int x0, int y0, int w, int h, uint8_t hi, uint8_t lo) {

int x1 = x0 + w - 1; if (x1 >= IMG_W) x1 = IMG_W - 1;

int y1 = y0 + h - 1; if (y1 >= IMG_H) y1 = IMG_H - 1;

if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0;

if (x1 <= x0 || y1 <= y0) return;

for (int x = x0; x <= x1; x++) {

int pTop = (y0 * IMG_W + x) * 2;

int pBot = (y1 * IMG_W + x) * 2;

buf[pTop] = hi; buf[pTop + 1] = lo;

buf[pBot] = hi; buf[pBot + 1] = lo;

}

for (int y = y0; y <= y1; y++) {

int pL = (y * IMG_W + x0) * 2;

int pR = (y * IMG_W + x1) * 2;

buf[pL] = hi; buf[pL + 1] = lo;

buf[pR] = hi; buf[pR + 1] = lo;

}

}

static void drawPtlGuide(uint8_t* buf) {
  for (int y = 0; y < IMG_H; y++) {
    for (int x = PTL_SPLIT_X - 2; x < PTL_SPLIT_X + 2; x++) {
      const int pos = (y * IMG_W + x) * 2;
      buf[pos] = 0xF8;
      buf[pos + 1] = 0x1F;
    }
  }
}
