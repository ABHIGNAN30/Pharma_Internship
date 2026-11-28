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



// ============================================================================

// 0. WI-FI CREDENTIALS

// ============================================================================

const char *ssid = "";

const char *password = "";



// ============================================================================

// 1. CAMERA PINOUT — ESP32-S3-WROOM-1 N16R8 CAM (CAMERA_MODEL_ESP32S3_EYE)

// ============================================================================

#define PWDN_GPIO_NUM -1

#define RESET_GPIO_NUM -1

#define XCLK_GPIO_NUM 15

#define SIOD_GPIO_NUM 4

#define SIOC_GPIO_NUM 5



#define Y9_GPIO_NUM 16

#define Y8_GPIO_NUM 17

#define Y7_GPIO_NUM 18

#define Y6_GPIO_NUM 12

#define Y5_GPIO_NUM 10

#define Y4_GPIO_NUM 8

#define Y3_GPIO_NUM 9

#define Y2_GPIO_NUM 11

#define VSYNC_GPIO_NUM 6

#define HREF_GPIO_NUM 7

#define PCLK_GPIO_NUM 13



#define ONBOARD_LED_PIN 2



// ============================================================================

// 2. LED OUTPUT PINS (100% Free GPIOs — Driven Automatically + Shown in Serial)

// ============================================================================

static const int LED_PINS[6] = {

1, // LED 1 -> PTL A (Orange)

14, // LED 2 -> PTL B (Blue)

21, // LED 3 -> PTL C (Green)

41, // LED 4 -> PTL D (Purple)

42, // LED 5 -> PTL E (Yellow)

47 // LED 6 -> PTL F (Brown)

};



static const char PTL_LETTERS[6] = {'A', 'B', 'C', 'D', 'E', 'F'};

static const char* PTL_COLORS[6] = {"Orange", "Blue", "Green", "Purple", "Yellow", "Brown"};



#define LED_ACTIVE_LOW 0



// ============================================================================

// 3. RESOLUTION (HVGA 480x320) & LIVE-TUNABLE PARAMETERS

// ============================================================================

static const int IMG_W = 480;

static const int IMG_H = 320;

static const int IMG_PIXELS = IMG_W * IMG_H;
static const size_t FRAME_BYTES = IMG_PIXELS * 2;
static const size_t CAMERA_JPEG_BYTES = 128 * 1024;
static const int STANDARD_PREVIEW_QUALITY = 75;
static const int PTL_SPLIT_X = IMG_W / 2;



static const int COARSE_STEP = 4;
static const int CW = IMG_W / COARSE_STEP;

static const int CH = IMG_H / COARSE_STEP;

static const int C_PIXELS = CW * CH;



static const int CONFIRM_ON_FRAMES = 2;

static const int CONFIRM_OFF_FRAMES = 3;



static bool g_camRunning = true;

static int g_whiteMinMaxCh = 115;

static int g_whiteMaxDiff = 72;

static int g_inkMinDrop = 26;

static int g_minIouPct = 48;

static bool g_relaxedColor = false;

static bool g_torchOn = false;



// ============================================================================

// 4. CLEAN 16x20 BINARY TEMPLATES (Calibrated from ptl-A.jpg .. ptl-F.jpg)

// ============================================================================

static const uint16_t TEMPLATES[6][20] = {

// PTL A

{ 0x07C0, 0x07E0, 0x07E0, 0x07E0, 0x0FF0, 0x0FF0, 0x0EF0, 0x1E78, 0x1E78, 0x1E78,

0x1C78, 0x3C7C, 0x3FFC, 0x3FFC, 0x7FFE, 0x7FFE, 0x781E, 0xF81F, 0xF00F, 0xF00F },

// PTL B

{ 0xFFE0, 0xFFF8, 0xFFFC, 0xFFFE, 0xF83E, 0xF83E, 0xF83E, 0xF87C, 0xFFF8, 0xFFF0,

0xFFFC, 0xFCFE, 0xF83F, 0xF81F, 0xF81F, 0xF81F, 0xF87F, 0xFFFE, 0xFFFC, 0xFFF0 },

// PTL C

{ 0x01FE, 0x07FF, 0x1FFF, 0x3FFF, 0x3F03, 0x7E00, 0x7C00, 0xF800, 0xF800, 0xF800,

0xF800, 0xF800, 0xF800, 0xFC00, 0x7E00, 0x7F01, 0x3FFF, 0x1FFF, 0x0FFF, 0x03FF },

// PTL D

{ 0xFFC0, 0xFFF0, 0xFFF8, 0xFFFC, 0xF07E, 0xF03E, 0xF01F, 0xF01F, 0xF01F, 0xF00F,

0xF00F, 0xF00F, 0xF01F, 0xF01F, 0xF01E, 0xF03E, 0xF07E, 0xFFFC, 0xFFF8, 0xFFF0 },

// PTL E

{ 0xFFFE, 0xFFFE, 0xFFFE, 0xFE7E, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFFF0, 0xFFFE,

0xFFFE, 0xFFFE, 0xFE00, 0xFC00, 0xFC00, 0xFC00, 0xFF90, 0xFFFF, 0xFFFF, 0xFFFF },

// PTL F

{ 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFFFE,

0xFFFE, 0xFFFE, 0xFFFE, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFC00 }

};



// ============================================================================

// 5. PSRAM BUFFERS & STATE

// ============================================================================

static uint8_t* g_r = nullptr;

static uint8_t* g_g = nullptr;

static uint8_t* g_b = nullptr;

static uint8_t* g_whiteMask = nullptr;

static uint8_t* g_cWhiteVis = nullptr;

static uint8_t* g_inkMask = nullptr;

static uint16_t* g_inkId = nullptr;

static int32_t* g_queue = nullptr;

static uint8_t* g_previewBuf = nullptr;
static uint8_t* g_frameBuf = nullptr;
static uint8_t* g_previewJpeg = nullptr;
static uint8_t* g_frameJpeg = nullptr;
static size_t g_frameJpegLen = 0;

static bool g_wifiConnected = false;



static int g_activePTL = -1;

static int g_pendingPTL = -1;

static int g_pendingCount = 0;

static bool g_verboseDebug = false;

static unsigned long g_lastHeartbeatMs = 0;

static unsigned long g_lastFrameMs = 0;



struct DetectResult {

int ptlIdx;

int iouPct;

int colorScore;

int hue, sat, val, relV;

int bx, by, bw, bh;

int px0, py0, px1, py1;

int whiteCount;

char diag[112];

};



static DetectResult g_lastRes;

struct PreviewStatus {
  DetectResult result{};
  unsigned long frameMs = 0;
  uint32_t frameId = 0;
  int active = -1;
  size_t jpegLen = 0;
  bool running = true;
  bool ready = false;
};

struct CameraControl {
  char name[16];
  int value;
};

static PreviewStatus g_preview;
static SemaphoreHandle_t g_previewMutex = nullptr;
static const int CAMERA_CONTROL_QUEUE_SIZE = 16;
static QueueHandle_t g_cameraControls = nullptr;
static uint8_t* g_httpFrame = nullptr;
static int g_jpegQuality = STANDARD_PREVIEW_QUALITY;  // HTTP server task only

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

struct PtlGlyph {
  int16_t x0, y0, x1, y1; // Exclusive right and bottom edges
};



// ============================================================================

// 6. HELPERS — LEDS, CAMERA START/STOP, OVERLAY BOXES, HSV, SHIFT-IOU

// ============================================================================

static void setLedOutputs(int activeIdx) {

for (int i = 0; i < 6; i++) {

bool on = (i == activeIdx);

digitalWrite(LED_PINS[i], LED_ACTIVE_LOW ? (on ? LOW : HIGH) : (on ? HIGH : LOW));

}
}

static void setActivePTL(int nextIdx) {
  const int previousIdx = g_activePTL;
  g_activePTL = nextIdx;
  setLedOutputs(nextIdx);
  if (previousIdx >= 0 && previousIdx != nextIdx) {
    Serial.printf("[LED] LED %d OFF (PTL %c)\n", previousIdx + 1, PTL_LETTERS[previousIdx]);
  }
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

static void rgbToHsvFast(int r, int g, int b, int& h, int& s, int& v) {

int mx = r; if (g > mx) mx = g; if (b > mx) mx = b;

int mn = r; if (g < mn) mn = g; if (b < mn) mn = b;

int d = mx - mn;

v = mx;

s = (mx == 0) ? 0 : (d * 255) / mx;

if (d == 0) h = 0;

else if (mx == r) { h = (60 * (g - b)) / d; if (h < 0) h += 360; }

else if (mx == g) h = 120 + (60 * (b - r)) / d;

else h = 240 + (60 * (r - g)) / d;

}



// Share the blue-shifted purple boundary between B and D.
static bool isMutedViolet(int h, int s, int rv, int r, int g, int b) {
  return h >= 222 && h <= 250 && s >= 43 && s <= 125 &&
      rv <= 72 && r >= g - 14 && b >= max(r, g) + 22;
}

static int colorMatchScore(int idx, int r, int g, int b, int bgR, int bgG, int bgB,

int& outH, int& outS, int& outV, int& outRelV) {

rgbToHsvFast(r, g, b, outH, outS, outV);

int bgV = bgR; if (bgG > bgV) bgV = bgG; if (bgB > bgV) bgV = bgB;

if (bgV < 1) bgV = 1;

outRelV = (outV * 100) / bgV;



int mx = r; if (g > mx) mx = g; if (b > mx) mx = b;

int mn = r; if (g < mn) mn = g; if (b < mn) mn = b;

int chroma = mx - mn;



int h = outH, s = outS, rv = outRelV;

int relax = g_relaxedColor ? 15 : 0;
const int orangeYellowHue = 46;
const int blueMaxHue = 250;
const int brownMaxRelV = 66;



// Brown can lose much of its absolute chroma against a cyan display.
if (idx == 5 && bgG >= bgR + 10 && bgB >= bgR + 10 && rv <= 55 &&
    (r - g) - (bgR - bgG) >= 14 && (r - b) - (bgR - bgB) >= 27 &&
    r >= g - 5 && r >= b) return 70;
// A dark brown F can approach gray on a brightly lit display. Require
// a warm channel ordering and strong contrast against the background.
if (idx == 5 && rv <= 44 && h >= 42 && h <= 72 &&
    r >= g - 3 && r >= b + 8 && g >= b + 5) return 70;
if (chroma < (g_relaxedColor ? 10 : 14)) return 0;

// A cool background can make dark purple look blue. Check whether the
// letter still has more red relative to green than the background does.
const bool coolBackground = bgG >= bgR + 6 && bgB >= bgR + 6;
const int redOverGreen = (r - g) - (bgR - bgG);
const bool purpleUnderCoolLight = coolBackground && h >= 190 && h <= blueMaxHue && rv <= 60 &&
    b >= g + 4 && redOverGreen >= 0 && (b - g) - (bgB - bgG) >= 7;
const bool violetUnderCoolLight = coolBackground && h >= 222 && h <= blueMaxHue &&
    rv <= 65 && s >= 30 && redOverGreen >= 8 && b - g >= 2 * max(0, g - r);


const bool coolViolet = s <= 155 && (purpleUnderCoolLight || violetUnderCoolLight);

switch (idx) {

case 0: // A — Orange

if ((!g_relaxedColor && h < 8) || h >= orangeYellowHue || rv <= brownMaxRelV) return 0;

if (h >= (8 - relax) && h <= (45 + relax) && s >= (42 - relax) && rv >= 50 && r > b + 28) return 100;

if (h >= 0 && h <= 52 && s >= 28 && rv >= 44 && r > b + 18) return 70;

return 0;

case 1: // B — Blue (B > R + 12)

if ((!g_relaxedColor && h < 190) || h > blueMaxHue || coolViolet || isMutedViolet(h, s, rv, r, g, b)) return 0;

if (h >= (185 - relax) && h <= (252 + relax) && s >= (35 - relax) && rv <= 88 && b > r + 12) return 100;

if (h >= 170 && h <= 262 && s >= 22 && rv <= 92 && b > r + 6) return 70;

return 0;

case 2: // C — True Green ONLY (blocks H~88 greenish-black "PTL No" text!)

if (h >= (110 - relax) && h <= (178 + relax) && s >= (60 - relax) && rv <= 86 && g > r + 25 && g > b + 14) return 100;

if (h >= (102 - relax) && h <= (182 + relax) && s >= (45 - relax) && rv <= 90 && g > r + 20 && g > b + 12) return 70;

return 0;

case 3: // D — Purple
      if (h <= blueMaxHue) return coolViolet ? 70 : 0;
      if (h >= (220 - relax) && h <= (345 + relax) && s >= (16 - relax/2) && rv <= 88 && b > g + 4 && r >= g) return 100;
      if (h >= 210 && h <= 355 && s >= 12 && rv <= 92 && b > g + 2) return 70;
      return 0;

case 4: // E — Yellow (R and G well above B)

if (h < orangeYellowHue) return 0;

if (h >= (30 - relax) && h <= (78 + relax) && s >= (30 - relax) && rv >= 56 && r > b + 25 && g > b + 18) return 100;

if (h >= 24 && h <= 86 && s >= 18 && rv >= 50 && r > b + 16 && g > b + 10) return 70;

return 0;

case 5: // F — Brown (warm dark: R > G and R > B + 12)

if (coolBackground && h >= orangeYellowHue && h <= 75 && rv <= 50 &&
    redOverGreen >= 8 && g >= b + 8 && r >= b + 10) return 70;

if (rv > brownMaxRelV || (h >= orangeYellowHue && h < 320)) return 0;

if ((h <= (45 + relax) || h >= (335 - relax)) && s >= (18 - relax/2) && rv <= 74 && r > b + 12 && r >= g + 4) return 100;

if ((h <= 55 || h >= 320) && s >= 12 && rv <= 80 && r > b + 8) return 70;

return 0;

}

return 0;

}



static inline int popcount16(uint16_t x) {

return __builtin_popcount((unsigned int)x);

}



static int shiftTolerantIoU(const uint16_t cand[20], const uint16_t tpl[20]) {

static const int DX[5] = {0, -1, 1, 0, 0};

static const int DY[5] = {0, 0, 0, -1, 1};

int bestIou = 0;

for (int m = 0; m < 5; m++) {

int dx = DX[m], dy = DY[m];

int inter = 0, uni = 0;

for (int r = 0; r < 20; r++) {

int sr = r - dy;

uint16_t cRow = (sr >= 0 && sr < 20) ? cand[sr] : 0;

if (dx == 1) cRow = (uint16_t)(cRow >> 1);

if (dx == -1) cRow = (uint16_t)(cRow << 1);

inter += popcount16(cRow & tpl[r]);

uni += popcount16(cRow | tpl[r]);

}

if (uni > 0) {

int iou = (inter * 100) / uni;

if (iou > bestIou) bestIou = iou;

}

}

return bestIou;

}

static int countGlyphOpenings(const uint16_t rows[20], int minArea) {
  uint16_t visited[20] = {};
  uint16_t queue[320];
  int openings = 0;
  for (int y = 0; y < 20; y++) {
    for (int x = 0; x < 16; x++) {
      const uint16_t bit = 0x8000U >> x;
      if ((rows[y] | visited[y]) & bit) continue;

      int head = 0, tail = 0;
      bool reachesEdge = false;
      visited[y] |= bit;
      queue[tail++] = y * 16 + x;
      while (head < tail) {
        const int point = queue[head++];
        const int px = point % 16, py = point / 16;
        if (px == 0 || px == 15 || py == 0 || py == 19) reachesEdge = true;
        const int nx[4] = {px - 1, px + 1, px, px};
        const int ny[4] = {py, py, py - 1, py + 1};
        for (int k = 0; k < 4; k++) {
          if (nx[k] < 0 || nx[k] >= 16 || ny[k] < 0 || ny[k] >= 20) continue;
          const uint16_t nextBit = 0x8000U >> nx[k];
          if ((rows[ny[k]] | visited[ny[k]]) & nextBit) continue;
          visited[ny[k]] |= nextBit;
          queue[tail++] = ny[k] * 16 + nx[k];
        }
      }
      if (!reachesEdge && tail >= minArea) openings++;
    }
  }
  return openings;
}

static bool hasAShape(const uint16_t rows[20], int iou) {
  // The two feet separate A from a closed-top 4 with a single lower stem.
  int splitRows = 0;
  for (int y = 16; y < 20; y++) {
    const uint16_t row = rows[y];
    if ((row & 0xF000U) && (row & 0x000FU) && !(row & 0x03C0U)) splitRows++;
  }
  if (splitRows < 2) return false;
  const int openings = countGlyphOpenings(rows, 3);
  // A small, blurred opening can fill in even when the split legs are clear.
  return openings == 1 || (openings == 0 && iou >= 80);
}

static bool hasDShape(const uint16_t rows[20]) {
  const uint16_t top = rows[1] ? rows[1] : rows[2];
  const uint16_t bottom = rows[18] ? rows[18] : rows[17];
  const uint16_t upperMiddle = rows[7];
  const uint16_t lowerMiddle = rows[12];
  if (!top || !bottom || !upperMiddle || !lowerMiddle) return false;

  // D has a straight left stem and an inset right edge at the top and bottom.
  // Compare both ends together so a small slant can shift them in opposite directions.
  const int leftInset = __builtin_clz(top) + __builtin_clz(bottom) -
      __builtin_clz(upperMiddle) - __builtin_clz(lowerMiddle);
  const int rightInset = __builtin_ctz(top) + __builtin_ctz(bottom) -
      __builtin_ctz(upperMiddle) - __builtin_ctz(lowerMiddle);
  if (leftInset > 4 || rightInset < 3) return false;

  // Both sides of an O curve inward. A D's right edge should curve
  // appreciably more than its left edge across the top and bottom.
  int capAsymmetry = 0, middleAsymmetry = 0;
  int capRows = 0, middleRows = 0;
  for (int y = 1; y <= 18; y++) {
    if (!rows[y]) continue;
    const int asymmetry = __builtin_ctz(rows[y]) - (__builtin_clz(rows[y]) - 16);
    if (y <= 3 || y >= 16) {
      capAsymmetry += asymmetry;
      capRows++;
    } else if (y >= 6 && y <= 13) {
      middleAsymmetry += asymmetry;
      middleRows++;
    }
  }
  return capRows >= 4 && middleRows >= 6 &&
      5 * (capAsymmetry * middleRows - middleAsymmetry * capRows) >= 6 * capRows * middleRows;
}

static bool hasLeftStem(const uint16_t rows[20], int columns) {
  for (int x = 0; x < columns; x++) {
    const uint16_t column = 0x8000U >> x;
    int filled = 0;
    for (int y = 2; y < 18; y++) {
      if (rows[y] & column) filled++;
    }
    if (filled >= 13) return true;
  }
  return false;
}

static bool hasBShape(const uint16_t rows[20]) {
  // B's straight stem reaches the top. A small, rotated B can leave a few
  // stray pixels above the main stroke, so allow a stem starting at row two.
  const uint16_t top = rows[0] | rows[1] | (rows[2] & rows[3] & rows[4] & 0x8000U);
  for (int x = 0; x < 3; x++) {
    const uint16_t column = 0x8000U >> x;
    if (!(top & column)) continue;
    int filled = 0;
    for (int y = 2; y < 18; y++) {
      if (rows[y] & column) filled++;
    }
    // Ignore tiny holes from noise and require the two larger openings.
    if (filled >= 13) return countGlyphOpenings(rows, 6) == 2;
  }
  return false;
}

static bool hasEShape(const uint16_t rows[20]) {
  // The long top and middle arms distinguish E from a yellow L.
  int topArmRows = 0, middleArmRows = 0;
  for (int y = 0; y <= 5; y++) {
    if (popcount16(rows[y] & 0x00FFU) >= 4) topArmRows++;
  }
  for (int y = 6; y <= 14; y++) {
    if (popcount16(rows[y] & 0x00FFU) >= 3) middleArmRows++;
  }
  return topArmRows >= 2 && middleArmRows >= 2;
}

static bool hasFShape(const uint16_t rows[20], int iou) {
  int topBarRows = 0, middleBarRows = 0;
  for (int y = 0; y < 5; y++) {
    if (popcount16(rows[y] & 0x00FFU) >= 4) topBarRows++;
  }
  for (int y = 6; y < 14; y++) {
    // A strong F match can have a shorter center arm under blur.
    const bool longArm = popcount16(rows[y] & 0x00FFU) >= 4;
    const bool shortArm = iou >= 60 && popcount16(rows[y] & 0x01FFU) >= 3;
    if (longArm || shortArm) middleBarRows++;
  }
  // A P can match both bars, but its upper bowl closes on the right.
  int openUpperRows = 0;
  for (int y = 5; y < 9; y++) {
    if (popcount16(rows[y] & 0x003FU) <= 1) openUpperRows++;
  }
  return topBarRows >= 2 && middleBarRows >= 1 && openUpperRows >= 2 &&
      hasLeftStem(rows, 8) && countGlyphOpenings(rows, 12) == 0;
}



// ============================================================================

// 7. CORE DETECTOR (Coarse white-area scan, then full-resolution verification)

// ============================================================================

static const int FIRST_LABEL_GLYPH_MARK = 3;

static bool matchesPtlGlyph(const PtlGlyph& glyph, int mark, int expected, int minScore);
static bool matchesPtlGlyph(const PtlGlyph& glyph, int mark, int expected, int minScore) {
  // Individual P, T, L, N and o shapes normalized from the reference cards.
  static const uint16_t GLYPHS[5][20] = {
    {0xFFE0, 0xFFFC, 0xFFFE, 0xFCFE, 0xF83F, 0xF81F, 0xF81F, 0xF81F, 0xF81F, 0xF83E,
     0xFFFE, 0xFFF8, 0xFFF0, 0xF800, 0xF800, 0xF800, 0xF800, 0xF800, 0xF800, 0xF800},
    {0xFFFF, 0xFFFF, 0xFFFF, 0x07C0, 0x03C0, 0x03C0, 0x03C0, 0x03C0, 0x03C0, 0x03C0,
     0x03C0, 0x03C0, 0x03C0, 0x03C0, 0x03C0, 0x03C0, 0x03C0, 0x03C0, 0x03C0, 0x03C0},
    {0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFC00,
     0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFC00, 0xFFFC, 0xFFFF, 0xFFFF, 0xFFFF},
    {0x7007, 0xF80F, 0xFC0F, 0xFC0F, 0xFE0F, 0xFE0F, 0xFF0F, 0xF78F, 0xF78F, 0xF3CF,
     0xF1CF, 0xF1EF, 0xF0EF, 0xF0FF, 0xF07F, 0xF03F, 0xF03F, 0xF01F, 0xF01F, 0x600F},
    {0x07E0, 0x1FF8, 0x3FF8, 0x3FFC, 0x7FFE, 0x7C3E, 0xF81F, 0xF81F, 0xF00F, 0xF00F,
     0xF00F, 0xF00F, 0xF01F, 0x781E, 0x781E, 0x7EFE, 0x7FFC, 0x3FFC, 0x1FF8, 0x07E0}
  };

  const int w = glyph.x1 - glyph.x0;
  const int h = glyph.y1 - glyph.y0;
  uint16_t rows[20];
  for (int ty = 0; ty < 20; ty++) {
    const int y = glyph.y0 + ((2 * ty + 1) * h) / 40;
    uint16_t bits = 0;
    for (int tx = 0; tx < 16; tx++) {
      const int x = glyph.x0 + ((2 * tx + 1) * w) / 32;
      if (g_inkMask[y * IMG_W + x] == mark) bits |= 1U << (15 - tx);
    }
    rows[ty] = bits;
  }

  const int expectedScore = shiftTolerantIoU(rows, GLYPHS[expected]);
  if (expectedScore < minScore) return false;
  for (int other = 0; other < 5; other++) {
    if (other != expected && shiftTolerantIoU(rows, GLYPHS[other]) >= expectedScore) return false;
  }

  if (expected == 0) {
    // P has a right side to its upper bowl and a single stem below it.
    // F lacks the bowl, and R has an additional stroke on the lower right.
    int bowlRows = 0, lowerRightRows = 0;
    for (int y = 4; y < 9; y++) {
      if (rows[y] & 0x003FU) bowlRows++;
    }
    for (int y = 14; y < 20; y++) {
      if (rows[y] & 0x007FU) lowerRightRows++;
    }
    if (bowlRows < 3 || lowerRightRows >= 3) return false;
  }
  if (expected == 3) {
    static const uint16_t M_LOOKALIKE[2][20] = {
    {0x7C3E, 0x7C3E, 0x7C3E, 0x7C3E, 0x7C3E, 0x7E7E, 0x7E7E, 0x7E7E, 0x766E, 0x766E,
     0x766E, 0x77EE, 0x77EE, 0x73CE, 0x73CE, 0x73CE, 0x73CE, 0x73CE, 0x73CE, 0x718E},
    {0x781C, 0x781E, 0x7C1E, 0x7C3E, 0x7C3E, 0x7C3E, 0x6C36, 0x6E66, 0x6666, 0x6666,
     0x666E, 0x666E, 0x67EE, 0x63CE, 0x63CE, 0x63CE, 0x63CE, 0x638E, 0x618E, 0x6186}
    };
    for (const auto& lookalike : M_LOOKALIKE) {
      if (shiftTolerantIoU(rows, lookalike) >= expectedScore) return false;
    }
  }
  return true;
}

static int labelLuminance(int pixel) {
  return (g_r[pixel] + 2 * g_g[pixel] + g_b[pixel]) / 4;
}

static int ptlLabelBackground(int top, int bottom) {
  int brightSum = 0, brightCount = 0;
  for (int y = top; y < bottom; y++) {
    for (int x = 0; x < PTL_SPLIT_X; x++) {
      const int luma = labelLuminance(y * IMG_W + x);
      if (luma >= 112) {
        brightSum += luma;
        brightCount++;
      }
    }
  }
  return brightCount < 200 ? 0 : brightSum / brightCount;
}

static void detectPtlLabel(DetectResult& best, int textLimit, int rowTop, int rowBottom, bool rowRetry) {
  if (textLimit == 0) return;
  // Normalized PTL No glyphs from the reference cards, in 16-bit sections.
  static const uint16_t LABEL[12][3] = {
    {0xF8FE, 0x2002, 0x0400}, {0xFCFF, 0x2007, 0x0C00},
    {0xCE18, 0x2007, 0x8C00}, {0xC618, 0x7007, 0x8C18},
    {0xC618, 0x7006, 0xCC3E}, {0xCE18, 0x3006, 0xEC67},
    {0xFC18, 0x3006, 0x6CE3}, {0xF018, 0x3006, 0x3CC3},
    {0xC018, 0x3006, 0x3CC3}, {0xC018, 0x3006, 0x1CE7},
    {0xC018, 0x3E06, 0x1C7E}, {0x0000, 0x0802, 0x041C}
  };

  // Segment the text by brightness contrast. Keep its pixels for template matching.
  for (int y = rowTop; y < rowBottom; y++) {
    for (int x = 0; x < PTL_SPLIT_X; x++) {
      const int p = y * IMG_W + x;
      g_inkMask[p] = labelLuminance(p) < textLimit;
    }
  }

  PtlGlyph glyphs[96];
  int glyphCount = 0;
  for (int x = 0; x < PTL_SPLIT_X; x++) {
    for (int y = rowTop; y < rowBottom; y++) {
      const int p = y * IMG_W + x;
      if (g_inkMask[p] != 1) continue;
      int left = x, top = y, right = x + 1, bottom = y + 1;
      int head = 0, tail = 0;
      g_queue[tail++] = p;
      g_inkMask[p] = 2;
      while (head < tail) {
        const int point = g_queue[head++];
        const int px = point % IMG_W, py = point / IMG_W;
        left = min(left, px);
        right = max(right, px + 1);
        top = min(top, py);
        bottom = max(bottom, py + 1);
        const int neighbors[4] = {point - 1, point + 1, point - IMG_W, point + IMG_W};
        const bool inBounds[4] = {px > 0, px + 1 < PTL_SPLIT_X, py > rowTop, py + 1 < rowBottom};
        for (int i = 0; i < 4; i++) {
          if (!inBounds[i] || g_inkMask[neighbors[i]] != 1) continue;
          g_inkMask[neighbors[i]] = 2;
          g_queue[tail++] = neighbors[i];
        }
      }

      const int w = right - left, h = bottom - top;
      if (left == 0 || right == PTL_SPLIT_X || top == rowTop || bottom == rowBottom) continue;
      if (h < 7 || w * 100 < h * 18 || w * 100 > h * 135 || tail * 5 < w * h) continue;
      if (glyphCount == 96) return;
      glyphs[glyphCount].x0 = left;
      glyphs[glyphCount].y0 = top;
      glyphs[glyphCount].x1 = right;
      glyphs[glyphCount].y1 = bottom;
      for (int j = 0; j < tail; j++) g_inkMask[g_queue[j]] = FIRST_LABEL_GLYPH_MARK + glyphCount;
      glyphCount++;
    }
  }

  int bestRank = 0;
  for (int i = 0; i + 4 < glyphCount; i++) {
    const int left = glyphs[i].x0, baseline = glyphs[i].y1;
    int top = glyphs[i].y0, right = glyphs[i].x1, bottom = baseline;
    const int h = baseline - top;
    if ((right - left) * 100 < h * 24) continue;
    int group[5];
    group[0] = i;
    int count = 1;
    for (int j = i + 1; j < glyphCount; j++) {
      const int gap = glyphs[j].x0 - right;
      const int height = glyphs[j].y1 - glyphs[j].y0;
      if (gap > h) break;
      // Strong horizontal compression can leave only a narrow L.
      if ((glyphs[j].x1 - glyphs[j].x0) * 100 < height * 24 && count != 2) continue;
      if (gap < -1 || abs(glyphs[j].y1 - baseline) * 3 > h || height * 10 < 6 * h || height * 10 > 13 * h) continue;
      right = glyphs[j].x1;
      top = min(top, (int)glyphs[j].y0);
      bottom = max(bottom, (int)glyphs[j].y1);
      group[count++] = j;
      if (count == 5) break;
    }

    const int w = right - left, height = bottom - top;
    if (count != 5 || w * 10 < height * 20 || w * 10 > height * 60) continue;
    const bool narrowLabel = w * 10 < height * 35;
    // The lowercase o is shorter than N. A numeral 0 usually reaches the cap line.
    const PtlGlyph& n = glyphs[group[3]];
    const PtlGlyph& o = glyphs[group[4]];
    if ((o.y1 - o.y0) * 100 > (n.y1 - n.y0) * 93) continue;
    const PtlGlyph& l = glyphs[group[2]];
    if (!narrowLabel && (l.x1 - l.x0) * 100 < (l.y1 - l.y0) * 24) continue;
    int intersection = 0, unionCount = 0;
    for (int ty = 0; ty < 12; ty++) {
      const int row = (top + ((2 * ty + 1) * height) / 24) * IMG_W;
      for (int section = 0; section < 3; section++) {
        uint16_t bits = 0;
        for (int bit = 0; bit < 16; bit++) {
          const int tx = 16 * section + bit;
          const int x = left + ((2 * tx + 1) * w) / 96;
          if (g_inkMask[row + x]) bits |= 1U << (15 - bit);
        }
        intersection += popcount16(bits & LABEL[ty][section]);
        unionCount += popcount16(bits | LABEL[ty][section]);
      }
    }

    const int score = (100 * intersection) / unionCount;
    // Prefer the reference proportions and require firmer glyph matches for a narrow label.
    const int rank = score + (narrowLabel ? 0 : 100);
    // Accept more variation in the word's spacing in a confirmed letter row
    // only when each of the five individual glyphs matches more strongly.
    const int minWordScore = narrowLabel ? 57 : (rowRetry ? 56 : 64);
    if (score < minWordScore || rank <= bestRank) continue;
    const int minGlyphScore = narrowLabel ? 60 : (rowRetry ? 52 : 45);
    int matched = 0;
    for (; matched < 5; matched++) {
      const int index = group[matched];
      if (!matchesPtlGlyph(glyphs[index], FIRST_LABEL_GLYPH_MARK + index, matched, minGlyphScore)) break;
    }
    if (matched != 5) continue;

    bestRank = rank;
    best.px0 = left;
    best.py0 = top;
    best.px1 = right;
    best.py1 = bottom;
  }
}

static DetectResult detectPTL(const uint8_t* rgb565Buf) {

DetectResult best;

memset(&best, 0, sizeof(best));

best.ptlIdx = -1;

snprintf(best.diag, sizeof(best.diag), "No bright white box found");



int totalWhite = 0;

for (int i = 0; i < IMG_PIXELS; i++) {

uint16_t px = ((uint16_t)rgb565Buf[i * 2] << 8) | rgb565Buf[i * 2 + 1];

uint8_t r = (uint8_t)((px >> 8) & 0xF8);

uint8_t g = (uint8_t)((px >> 3) & 0xFC);

uint8_t b = (uint8_t)((px << 3) & 0xF8);

g_r[i] = r; g_g[i] = g; g_b[i] = b;



uint8_t mx = r; if (g > mx) mx = g; if (b > mx) mx = b;

uint8_t mn = r; if (g < mn) mn = g; if (b < mn) mn = b;

uint8_t isW = (mx >= g_whiteMinMaxCh && (mx - mn) <= g_whiteMaxDiff) ? 1 : 0;

g_whiteMask[i] = isW;

totalWhite += isW;

}

best.whiteCount = totalWhite;

if (totalWhite < 500) return best;

const int labelLimit = ptlLabelBackground(0, IMG_H) * 56 / 100;
detectPtlLabel(best, labelLimit, 0, IMG_H, false);
if (best.px1 == 0) {
  snprintf(best.diag, sizeof(best.diag), "Looking for PTL No text on the left");
} else {
  snprintf(best.diag, sizeof(best.diag), "PTL No found, looking for A-F in the same row");
}



memset(g_cWhiteVis, 0, C_PIXELS);

int bestCombined = -1;

int bestRejectIou = 0;

uint16_t nextInkCompId = 1;



for (int cy0 = 0; cy0 < CH; cy0++) {

for (int cx0 = PTL_SPLIT_X / COARSE_STEP; cx0 < CW; cx0++) {

int cStart = cy0 * CW + cx0;

if (g_cWhiteVis[cStart]) continue;

if (!g_whiteMask[(cy0 * COARSE_STEP) * IMG_W + (cx0 * COARSE_STEP)]) continue;



int qHead = 0, qTail = 0;

g_queue[qTail++] = cStart;

g_cWhiteVis[cStart] = 1;



int cMinX = CW, cMinY = CH, cMaxX = 0, cMaxY = 0, cArea = 0;

while (qHead < qTail) {

int cIdx = g_queue[qHead++];

int x = cIdx % CW, y = cIdx / CW;

if (x < cMinX) cMinX = x; if (x > cMaxX) cMaxX = x;

if (y < cMinY) cMinY = y; if (y > cMaxY) cMaxY = y;

cArea++;



if (x > PTL_SPLIT_X / COARSE_STEP && !g_cWhiteVis[cIdx - 1] && g_whiteMask[(y * COARSE_STEP)*IMG_W + (x - 1) * COARSE_STEP]) { g_cWhiteVis[cIdx - 1] = 1; g_queue[qTail++] = cIdx - 1; }

if (x < CW - 1 && !g_cWhiteVis[cIdx + 1] && g_whiteMask[(y * COARSE_STEP)*IMG_W + (x + 1) * COARSE_STEP]) { g_cWhiteVis[cIdx + 1] = 1; g_queue[qTail++] = cIdx + 1; }

if (y > 0 && !g_cWhiteVis[cIdx - CW] && g_whiteMask[((y - 1) * COARSE_STEP)*IMG_W + x * COARSE_STEP]) { g_cWhiteVis[cIdx - CW] = 1; g_queue[qTail++] = cIdx - CW; }

if (y < CH - 1 && !g_cWhiteVis[cIdx + CW] && g_whiteMask[((y + 1) * COARSE_STEP)*IMG_W + x * COARSE_STEP]) { g_cWhiteVis[cIdx + CW] = 1; g_queue[qTail++] = cIdx + CW; }

}



int cww = cMaxX - cMinX + 1, cwh = cMaxY - cMinY + 1;

if (cww < 16 || cwh < 8 || cArea < 80) continue;



int minX = cMinX * COARSE_STEP, minY = cMinY * COARSE_STEP;

int maxX = (cMaxX + 1) * COARSE_STEP - 1; if (maxX >= IMG_W) maxX = IMG_W - 1;

int maxY = (cMaxY + 1) * COARSE_STEP - 1; if (maxY >= IMG_H) maxY = IMG_H - 1;



int64_t sumR = 0, sumG = 0, sumB = 0;

int wArea = 0;

for (int y = minY; y <= maxY; y++) {

int ro = y * IMG_W;

for (int x = minX; x <= maxX; x++) {

int p = ro + x;

if (g_whiteMask[p]) { sumR += g_r[p]; sumG += g_g[p]; sumB += g_b[p]; wArea++; }

}

}

if (wArea < 200) continue;



int bgR = (int)(sumR / wArea), bgG = (int)(sumG / wArea), bgB = (int)(sumB / wArea);
const int darkInkLimit = (max(max(bgR, bgG), bgB) * 55) / 100;
const uint8_t standardInk = 1, separatedInk = 2;
int separatedInkCount = 0;

for (int y = minY; y <= maxY; y++) {

int ro = y * IMG_W;
int rowR = 0, rowG = 0, rowB = 0, rowWhite = 0;
for (int x = minX; x <= maxX; x += 8) {
  const int p = ro + x;
  if (!g_whiteMask[p]) continue;
  rowR += g_r[p]; rowG += g_g[p]; rowB += g_b[p]; rowWhite++;
}
const bool cyanRow = rowWhite >= 6 && rowG - rowR >= 12 * rowWhite &&
    rowB - rowR >= 12 * rowWhite;

for (int x = minX; x <= maxX; x++) {

int p = ro + x;

const int r = g_r[p], g = g_g[p], b = g_b[p];
const int dr = bgR - r, dg = bgG - g, db = bgB - b;

int drop = dr; if (dg > drop) drop = dg; if (db > drop) drop = db;

const int dropSpread = drop - min(min(dr, dg), db);
const bool hasContrast = drop >= g_inkMinDrop;
const bool darkColored = hasContrast && max(max(r, g), b) <= darkInkLimit &&
    ((g >= r + 10 && g >= b + 3) || (b >= g + 4 && b >= r + 3));
const bool warmColored = hasContrast && r >= b + 12 && db - dr >= 30;
const bool mutedBrown = hasContrast && cyanRow && max(max(r, g), b) <= darkInkLimit &&
    r >= g - 5 && r >= b + 6;
const bool separated = darkColored || warmColored || mutedBrown;
g_inkMask[p] = (hasContrast && dropSpread >= 24 ? standardInk : 0) |
               (separated ? separatedInk : 0);
separatedInkCount += separated;

g_inkId[p] = 0;

}

}



// Retry with pixels that stand out from the screen's color cast.
for (int ink = standardInk; ink <= separatedInk; ink++) {
  if (ink == separatedInk) {
    if (best.ptlIdx >= 0 || separatedInkCount < 24) break;
    for (int y = minY; y <= maxY; y++) {
      memset(g_inkId + y * IMG_W + minX, 0, (maxX - minX + 1) * sizeof(*g_inkId));
    }
  }

for (int y0 = minY; y0 <= maxY; y0++) {

for (int x0 = minX; x0 <= maxX; x0++) {

int p0 = y0 * IMG_W + x0;

if (!(g_inkMask[p0] & ink) || g_inkId[p0] != 0) continue;



uint16_t compId = nextInkCompId++;

if (nextInkCompId == 0) nextInkCompId = 1;



int iqHead = 0, iqTail = 0;

g_queue[iqTail++] = p0;

g_inkId[p0] = compId;



int ixMin = IMG_W, iyMin = IMG_H, ixMax = 0, iyMax = 0;

int iArea = 0, maxDrop = 0;



while (iqHead < iqTail) {

int p = g_queue[iqHead++];

int cx = p % IMG_W, cy = p / IMG_W;

if (cx < ixMin) ixMin = cx; if (cx > ixMax) ixMax = cx;

if (cy < iyMin) iyMin = cy; if (cy > iyMax) iyMax = cy;

int dr = bgR - (int)g_r[p], dg = bgG - (int)g_g[p], db = bgB - (int)g_b[p];

int drop = dr; if (dg > drop) drop = dg; if (db > drop) drop = db;

if (drop > maxDrop) maxDrop = drop;

iArea++;



for (int dy = -1; dy <= 1; dy++) {

int ny = cy + dy; if (ny < minY || ny > maxY) continue;

int nRow = ny * IMG_W;

for (int dx = -1; dx <= 1; dx++) {

if (dx == 0 && dy == 0) continue;

int nx = cx + dx; if (nx < minX || nx > maxX) continue;

int np = nRow + nx;

if ((g_inkMask[np] & ink) && g_inkId[np] == 0) { g_inkId[np] = compId; g_queue[iqTail++] = np; }

}

}

}



int iw = ixMax - ixMin + 1, ih = iyMax - iyMin + 1;



// Reject partial/cut-off letters touching frame edges

if (ixMin <= PTL_SPLIT_X + 1 || iyMin <= 3 || ixMax >= IMG_W - 4 || iyMax >= IMG_H - 4) continue;

if (ih < 15 || iw < 8 || ih > (IMG_H * 7) / 8) continue;

const int labelHeight = best.py1 - best.py0;
if (labelHeight > 0) {
  const int overlap = min(best.py1, iyMax + 1) - max(best.py0, iyMin);
  if (overlap * 100 < min(labelHeight, ih) * 35) continue;
}

int aspect100 = (iw * 100) / ih;

if (aspect100 < 36 || aspect100 > 140) continue;

int fill100 = (iArea * 100) / (iw * ih);

if (fill100 < 18 || fill100 > 88) continue;



// Keep the letter's white margin inside the right side of the guide.

int leftPad = (ih * 45) / 100; if (leftPad < 6) leftPad = 6;

int lx0 = max(PTL_SPLIT_X, ixMin - leftPad - 1);

int lx1 = ixMin - 1;

int lwCnt = 0, lwTot = 0;

for (int yy = iyMin; yy <= iyMax; yy++) {

int ro = yy * IMG_W;

for (int xx = lx0; xx < lx1; xx++) { lwCnt += g_whiteMask[ro + xx]; lwTot++; }

}

if (lwTot == 0 || (lwCnt * 100) / lwTot < 80) continue;



// Clean right white margin (allows letter near right edge too)

int rightPad = iw / 3; if (rightPad < 4) rightPad = 4;

int rx0 = ixMax + 2;

int rx1 = ixMax + 2 + rightPad; if (rx1 > IMG_W) rx1 = IMG_W;

int rwCnt = 0, rwTot = 0;

for (int yy = iyMin; yy <= iyMax; yy++) {

int ro = yy * IMG_W;

for (int xx = rx0; xx < rx1; xx++) { rwCnt += g_whiteMask[ro + xx]; rwTot++; }

}

if (rwTot == 0 || (rwCnt * 100) / rwTot < 60) continue;



// Top & bottom white margins

int ty0 = iyMin - 4; if (ty0 < 0) ty0 = 0;

int ty1 = iyMin;

int by0 = iyMax + 1;

int by1 = iyMax + 5; if (by1 > IMG_H) by1 = IMG_H;

int twCnt = 0, twTot = 0, bwCnt = 0, bwTot = 0;

for (int xx = ixMin; xx <= ixMax; xx++) {

for (int yy = ty0; yy < ty1; yy++) { twCnt += g_whiteMask[yy * IMG_W + xx]; twTot++; }

for (int yy = by0; yy < by1; yy++) { bwCnt += g_whiteMask[yy * IMG_W + xx]; bwTot++; }

}

const int minVerticalMargin = (ink == separatedInk) ? 35 : 45;
if (twTot == 0 || bwTot == 0 || (twCnt * 100) / twTot < minVerticalMargin ||
    (bwCnt * 100) / bwTot < minVerticalMargin) continue;



// Core-pixel color average

int coreThresh = (maxDrop * 65) / 100;

if (coreThresh < g_inkMinDrop) coreThresh = g_inkMinDrop;

int64_t coreR = 0, coreG = 0, coreB = 0;

int coreCnt = 0;

for (int yy = iyMin; yy <= iyMax; yy++) {

int ro = yy * IMG_W;

for (int xx = ixMin; xx <= ixMax; xx++) {

int p = ro + xx;

if (g_inkId[p] != compId) continue;

int dr = bgR - (int)g_r[p], dg = bgG - (int)g_g[p], db = bgB - (int)g_b[p];

int drop = dr; if (dg > drop) drop = dg; if (db > drop) drop = db;

if (drop >= coreThresh) { coreR += g_r[p]; coreG += g_g[p]; coreB += g_b[p]; coreCnt++; }

}

}

if (coreCnt == 0) continue;

int avgR = (int)(coreR / coreCnt), avgG = (int)(coreG / coreCnt), avgB = (int)(coreB / coreCnt);



// Resample blob to 16x20 bitmask + structural checks (B vs D, C vs o)

uint16_t candRows[20];

int midFillCnt = 0;

int rightGapCnt = 0;

for (int ty = 0; ty < 20; ty++) {

int sy = iyMin + (ty * ih) / 20;

int sRow = sy * IMG_W;

uint16_t rowBits = 0;

for (int tx = 0; tx < 16; tx++) {

int sx = ixMin + (tx * iw) / 16;

if (g_inkId[sRow + sx] == compId) {

rowBits |= (uint16_t)(1U << (15 - tx));

if (ty >= 8 && ty <= 11 && tx >= 5 && tx <= 10) midFillCnt++;

if (ty >= 6 && ty <= 13 && tx >= 11 && tx <= 15) rightGapCnt++;

}

}

candRows[ty] = rowBits;

}

int midFillPct = (midFillCnt * 100) / 24;

int rightGapPct = (rightGapCnt * 100) / 40;



// STEP 1: Pick the single best-matching CHARACTER by shape first (ignores color)
          int bestK = -1, bestIou = 0;
          for (int k = 0; k < 6; k++) {
            int iouPct = shiftTolerantIoU(candRows, TEMPLATES[k]);
            if (iouPct > bestIou) {
              bestIou = iouPct;
              bestK = k;
            }
          }

          if (bestK >= 0) {
            int botBarCnt = 0;
            for (int r = 16; r < 20; r++) botBarCnt += popcount16(candRows[r] & 0x01FF);
            int botBarPct = (botBarCnt * 100) / 36;

            bool structOk = true;
            if (bestK == 1 && midFillPct < 32)  structOk = false;
            if (bestK == 2 && rightGapPct > 25) structOk = false;
            if (bestK == 3 && (midFillPct > 32 || rightGapPct < 25)) structOk = false;
            if (bestK == 4 && (midFillPct < 30 || botBarPct < 40))   structOk = false;
            if (bestK == 5 && botBarPct > 28)   structOk = false;

            // STEP 2: Verify COLOR for that exact winning character ONLY
            int hVal, sVal, vVal, rvVal;
            int cScore = colorMatchScore(bestK, avgR, avgG, avgB, bgR, bgG, bgB, hVal, sVal, vVal, rvVal);

            const bool orangeNearYellow = bestK == 0 && bestIou >= 84 && hVal >= 46 && hVal <= 51;
            const bool darkColoredLetter = (bestK == 3 && bestIou >= 65) ||
                (bestK == 5 && bestIou >= 60);
            if (structOk && cScore < 70 && (orangeNearYellow || darkColoredLetter)) {
              // Other rows can skew the white component's average. Measure
              // the white margin immediately beside this D or F before retrying.
              int localR = 0, localG = 0, localB = 0, localCount = 0;
              for (int y = iyMin; y <= iyMax; y += 2) {
                const int row = y * IMG_W;
                for (int x = lx0; x < lx1; x += 2) {
                  const int p = row + x;
                  if (!g_whiteMask[p]) continue;
                  localR += g_r[p]; localG += g_g[p]; localB += g_b[p]; localCount++;
                }
              }
              if (localCount > 0) {
                localR /= localCount;
                localG /= localCount;
                localB /= localCount;
                if (orangeNearYellow) {
                  // Correct a small green cast before classifying a clear A.
                  if (localG >= localR + 12) {
                    cScore = colorMatchScore(bestK, avgR, avgG - min(12, (localG - localR) / 2), avgB,
                                             localR, localG, localB, hVal, sVal, vVal, rvVal);
                  }
                } else {
                  cScore = colorMatchScore(bestK, avgR, avgG, avgB, localR, localG, localB,
                                           hVal, sVal, vVal, rvVal);
                }
              }
            }

            // A camera cast can move purple D toward blue. Limit this
            // fallback to a strong D match with red close to green.
            if (cScore < 70 && bestK == 3 && bestIou >= 72 &&
                isMutedViolet(hVal, sVal, rvVal, avgR, avgG, avgB)) {
              cScore = 70;
            }

            if (structOk && cScore >= 70 && bestIou >= g_minIouPct) {
              if (bestK == 0) structOk = hasAShape(candRows, bestIou);
              if (bestK == 1) structOk = hasBShape(candRows);
              if (bestK == 3) structOk = hasDShape(candRows);
              if (bestK == 4) structOk = hasEShape(candRows);
              if (bestK == 5) structOk = hasFShape(candRows, bestIou);
            }

            if (best.ptlIdx < 0 && bestIou >= 42 && bestIou > bestRejectIou) {
              bestRejectIou = bestIou;
              if (!structOk) {
                snprintf(best.diag, sizeof(best.diag),
                         "Rejected %c structure (mid=%d%% gap=%d%% bot=%d%%)",
                         PTL_LETTERS[bestK], midFillPct, rightGapPct, botBarPct);
              } else if (cScore < 70) {
                snprintf(best.diag, sizeof(best.diag),
                         "Shape %c (%d%%) WRONG COLOR RGB=(%d,%d,%d) HSV=(%d,%d,%d)",
                         PTL_LETTERS[bestK], bestIou, avgR, avgG, avgB, hVal, sVal, vVal);
              } else if (bestIou < g_minIouPct) {
                snprintf(best.diag, sizeof(best.diag),
                         "Shape %c (%d%% < min %d%%)", PTL_LETTERS[bestK], bestIou, g_minIouPct);
              }
            }

            // STEP 3: Keep the strongest letter that matches both shape and color.
            if (structOk && cScore >= 70 && bestIou >= g_minIouPct) {
              int combined = (bestIou * 8 + cScore * 2) / 10;
              if (combined > bestCombined) {
                bestCombined = combined;
                best.ptlIdx = bestK;
                best.iouPct = bestIou;
                best.colorScore = cScore;
                best.hue = hVal; best.sat = sVal; best.val = vVal; best.relV = rvVal;
                best.bx = ixMin; best.by = iyMin; best.bw = iw; best.bh = ih;
                snprintf(best.diag, sizeof(best.diag),
                         "OK: %c IoU=%d%% HSV=(%d,%d,%d) RGB=(%d,%d,%d)",
                         PTL_LETTERS[bestK], bestIou, hVal, sVal, vVal, avgR, avgG, avgB);
              }
            }
          }
        }
      }
      }
    }
  }
  if (best.ptlIdx >= 0 && best.px1 == 0) {
    // A workstation screen can brighten or tint the label unevenly. Retry the
    // complete five-glyph check using the background beside the detected letter.
    const int rowTop = max(0, best.by - best.bh / 2);
    const int rowBottom = min(IMG_H, best.by + best.bh + best.bh / 2);
    const int background = ptlLabelBackground(rowTop, rowBottom);
    detectPtlLabel(best, labelLimit, rowTop, rowBottom, true);
    if (best.px1 == 0) detectPtlLabel(best, background * 58 / 100, rowTop, rowBottom, true);
    if (best.px1 == 0) detectPtlLabel(best, background * 66 / 100, rowTop, rowBottom, true);
    const int overlap = min(best.py1, best.by + best.bh) - max(best.py0, best.by);
    if (best.px1 > 0 && overlap * 100 < min(best.py1 - best.py0, best.bh) * 35) {
      best.px0 = best.py0 = best.px1 = best.py1 = 0;
    }
  }
  if (best.ptlIdx >= 0 && best.px1 == 0) {
    snprintf(best.diag, sizeof(best.diag), "Found %c on the right, waiting for PTL No text on the left",
             PTL_LETTERS[best.ptlIdx]);
    best.ptlIdx = -1;
  }
  return best;
}



static void updatePtlState(const DetectResult& res) {
  const int rawIdx = res.ptlIdx;
  if (rawIdx == g_activePTL) {
    g_pendingPTL = rawIdx;
    g_pendingCount = 0;
    return;
  }

  if (rawIdx == g_pendingPTL) {
    g_pendingCount++;
  } else {
    g_pendingPTL = rawIdx;
    g_pendingCount = 1;
  }

  const int needed = rawIdx < 0 ? CONFIRM_OFF_FRAMES : CONFIRM_ON_FRAMES;
  if (g_pendingCount < needed) return;
  g_pendingCount = 0;
  setActivePTL(rawIdx);

  if (rawIdx >= 0) {
    Serial.printf(">>> [DETECTED] PTL No: %c (%s) | LED %d (GPIO %d) = ON [%s, %lu ms]\n",
                  PTL_LETTERS[rawIdx], PTL_COLORS[rawIdx], rawIdx + 1, LED_PINS[rawIdx],
                  res.diag, g_lastFrameMs);
  } else {
    Serial.printf(">>> [CLEARED] No PTL card | ALL LEDs = OFF [%s, %lu ms]\n", res.diag, g_lastFrameMs);
  }
}

// ============================================================================

// 8. WEB SERVER — START/STOP + LIVE HVGA PREVIEW + CAMERA RIG UI

// ============================================================================

static esp_err_t handleRoot(httpd_req_t* req) {

static const char HTML[] PROGMEM = R"rawliteral(

<!DOCTYPE html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">

<title>ESP32-S3 PTL Detector v3.3</title>

<style>

*{box-sizing:border-box}

body{font-family:system-ui,sans-serif;background:#0f172a;color:#e2e8f0;margin:0;padding:14px}

.wrap{max-width:980px;margin:auto;display:grid;grid-template-columns:1.25fr 1fr;gap:16px}

@media(max-width:760px){.wrap{grid-template-columns:1fr}}

.card{background:#1e293b;border:1px solid #334155;border-radius:12px;padding:14px}

h2{margin:0 0 10px;font-size:18px}

h3{margin:12px 0 8px;font-size:14px;color:#94a3b8;text-transform:uppercase;letter-spacing:.05em}

.preview{position:relative;overflow:hidden;border-radius:8px;border:2px solid #475569;background:#000}
#cam{width:100%;height:auto;aspect-ratio:480/320;display:block}
.overlays{position:absolute;inset:0;pointer-events:none}
.guide{position:absolute;top:0;bottom:0;left:50%;width:1%;transform:translateX(-50%);background:#ff00ff}
.match{position:absolute;border:2px solid}
#labelBox{border-color:cyan}
#letterBox{border-color:lime}

.badge{margin-top:10px;padding:10px 14px;border-radius:8px;font-size:20px;font-weight:700;text-align:center;background:#0f172a}

.badge.active{background:#15803d;color:#fff}

.badge.stopped{background:#7f1d1d;color:#fecaca}

.diag{margin-top:8px;font-family:monospace;font-size:12px;color:#cbd5e1;background:#0f172a;padding:8px;border-radius:6px}

.leds{display:grid;grid-template-columns:repeat(6,1fr);gap:6px;margin-top:10px}

.led{padding:8px 4px;border-radius:6px;text-align:center;font-size:12px;font-weight:700;background:#0f172a;border:1px solid #334155}

.led.on{background:#16a34a;border-color:#4ade80;color:#fff}

.row{display:flex;align-items:center;justify-content:space-between;gap:10px;margin:7px 0;font-size:13px}

.row label{flex:1}

.row input[type=range]{width:130px}

.val{width:34px;text-align:right;font-family:monospace;color:#38bdf8}

.btns{display:flex;flex-wrap:wrap;gap:6px;margin-top:8px}

button{padding:7px 11px;border:none;border-radius:6px;background:#2563eb;color:#fff;font-size:13px;cursor:pointer}

button.alt{background:#475569}

button.on{background:#16a34a}

button.stop{background:#dc2626;width:100%;padding:10px;font-size:15px;font-weight:700;margin-bottom:8px}

button.start{background:#16a34a;width:100%;padding:10px;font-size:15px;font-weight:700;margin-bottom:8px}

</style></head><body>

<div class="wrap">

<div class="card">

<h2>Live Camera · 480×320</h2>
<p>Place PTL No on the left and the colored letter in the same row on the right.</p>

<div class="preview">
<img id="cam" width="480" height="320" alt="Live camera preview">
<div class="overlays" id="overlays" hidden aria-hidden="true">
<div class="guide"></div>
<div class="match" id="labelBox" hidden></div>
<div class="match" id="letterBox" hidden></div>
</div>
</div>

<div id="badge" class="badge">Connecting...</div>

<div class="leds" id="leds"></div>

<div class="diag" id="diag">Waiting for frames...</div>

</div>

<div class="card">

<h2>Camera Rig & Detector Settings</h2>

<button id="b_cam" class="stop" onclick="toggleCam()">Stop Camera</button>

<h3>Camera Sensor</h3>

<div class="row"><label>AE Exposure Level (monitor fix)</label><input type="range" min="-2" max="2" value="-1" oninput="setVar('ae_level',this.value,'v_ae')"><span class="val" id="v_ae">-1</span></div>

<div class="row"><label>Brightness</label><input type="range" min="-2" max="2" value="0" oninput="setVar('brightness',this.value,'v_br')"><span class="val" id="v_br">0</span></div>

<div class="row"><label>Contrast</label><input type="range" min="-2" max="2" value="1" oninput="setVar('contrast',this.value,'v_co')"><span class="val" id="v_co">1</span></div>

<div class="row"><label>Saturation</label><input type="range" min="-2" max="2" value="1" oninput="setVar('saturation',this.value,'v_sa')"><span class="val" id="v_sa">1</span></div>

<div class="row">
<label for="qualityPreset">Preview Quality</label>
<select id="qualityPreset" onchange="if (this.value) applyPreviewQuality(Number(this.value))">
<option value="45">Low</option>
<option value="75" selected>Standard (Fast)</option>
<option value="90">High</option>
<option value="" disabled>Custom</option>
</select>
</div>
<div class="row">
<label for="qualitySlider">JPEG Quality</label>
<input id="qualitySlider" type="range" min="20" max="90" value="75"
       oninput="qualityInitialized=true; showPreviewQuality(Number(this.value))"
       onchange="applyPreviewQuality(Number(this.value))">
<output class="val" id="v_q" for="qualitySlider">75</output>
</div>
<span id="qualityError" role="status"></span>

<div class="row"><label>Manual Exposure (when AEC off)</label><input type="range" min="20" max="1200" step="20" value="300" oninput="setVar('aec_value',this.value,'v_ev')"><span class="val" id="v_ev">300</span></div>

<div class="btns">

<button id="b_vflip" class="on" onclick="tog('vflip',this)">V-Flip</button>

<button id="b_hmirror" class="on" onclick="tog('hmirror',this)">H-Mirror</button>

<button id="b_aec" class="on" onclick="tog('aec',this)">Auto Exposure: ON</button>

<button id="b_awb" class="on" onclick="tog('awb',this)">Auto WB: ON</button>

<button id="b_torch" class="alt" onclick="tog('torch',this)">Board LED (IO2)</button>

</div>

<h3>PTL Detector Tuning</h3>

<div class="row"><label>Min Shape Match (IoU %)</label><input type="range" min="35" max="75" value="48" oninput="setVar('min_iou',this.value,'v_iou')"><span class="val" id="v_iou">48</span></div>

<div class="row"><label>Ink Sensitivity (Drop)</label><input type="range" min="16" max="60" value="26" oninput="setVar('ink_drop',this.value,'v_ink')"><span class="val" id="v_ink">26</span></div>

<div class="btns">

<button id="b_relax" class="alt" onclick="tog('relax_col',this)">Relaxed Color: OFF</button>

</div>

</div>

</div>

<script>

const letters=['A','B','C','D','E','F'];

const st={cam_run:1,vflip:1,hmirror:1,aec:1,awb:1,torch:0,relax_col:0};

function setVar(k,v,id){ document.getElementById(id).textContent=v; fetch(`/control?var=${k}&val=${v}`); }

let qualityInitialized = false;
let qualityRequests = Promise.resolve();
function showPreviewQuality(value) {
  document.getElementById('qualitySlider').value = value;
  document.getElementById('v_q').value = value;
  document.getElementById('qualityPreset').value = [45,75,90].includes(value) ? value : '';
}
function applyPreviewQuality(value) {
  qualityInitialized = true;
  showPreviewQuality(value);
  const error = document.getElementById('qualityError');
  qualityRequests = qualityRequests.then(async () => {
    try {
      const response = await fetch(`/control?var=quality&val=${value}`);
      if (!response.ok) throw new Error();
      error.textContent = '';
    } catch (err) {
      error.textContent = 'Preview quality could not be updated.';
    }
  });
}

function toggleCam(){

st.cam_run = st.cam_run ? 0 : 1;

const btn = document.getElementById('b_cam');

btn.className = st.cam_run ? 'stop' : 'start';

btn.textContent = st.cam_run ? 'Stop Camera' : 'Start Camera';

fetch(`/control?var=cam_run&val=${st.cam_run}`);

}

function tog(k,el){

st[k]=st[k]?0:1; el.className=st[k]?'on':'alt';

if(k==='aec') el.textContent='Auto Exposure: '+(st[k]?'ON':'OFF');

if(k==='awb') el.textContent='Auto WB: '+(st[k]?'ON':'OFF');

if(k==='relax_col') el.textContent='Relaxed Color: '+(st[k]?'ON':'OFF');

fetch(`/control?var=${k}&val=${st[k]}`);

}

function renderStatus(d, previewIntervalMs) {
  if (!qualityInitialized && Number.isInteger(d.quality)) {
    showPreviewQuality(d.quality);
    qualityInitialized = true;
  }

  const badge = document.getElementById('badge');
  const button = document.getElementById('b_cam');
  st.cam_run = d.running ? 1 : 0;
  button.className = d.running ? 'stop' : 'start';
  button.textContent = d.running ? 'Stop Camera' : 'Start Camera';

  if (!d.running) {
    badge.className = 'badge stopped';
    badge.textContent = 'CAMERA STOPPED — ALL LEDs OFF';
  } else if (d.ptl === 'NONE') {
    badge.className = 'badge';
    badge.textContent = 'NO PTL DETECTED — ALL LEDs OFF';
  } else {
    badge.className = 'badge active';
    badge.textContent = `PTL ${d.ptl} → LED ${d.led} (GPIO ${d.gpio}) ON [${d.iou}%]`;
  }

  document.getElementById('leds').innerHTML = letters.map((letter, i) =>
    `<div class="led ${d.running && d.led === i + 1 ? 'on' : ''}">LED ${i + 1}<br>${letter}</div>`
  ).join('');
  const previewTiming = previewIntervalMs === undefined ? '' : ` | preview ${previewIntervalMs} ms`;
  document.getElementById('diag').textContent = d.running
    ? `${d.diag} | white=${d.white} | frame ${d.ms} ms${previewTiming}`
    : 'Camera paused (Serial monitor paused)';
}

let previewUrl;
let previousPreviewMs;
let lastPreviewIntervalMs;
let lastPreviewId;
function placeMatch(id, [x, y, w, h]) {
  const box = document.getElementById(id);
  box.hidden = w <= 0 || h <= 0;
  if (box.hidden) return;
  const img = document.getElementById('cam');
  const frameWidth = Number(img.getAttribute('width'));
  const frameHeight = Number(img.getAttribute('height'));
  box.style.left = (100 * x / frameWidth) + '%';
  box.style.top = (100 * y / frameHeight) + '%';
  box.style.width = (100 * w / frameWidth) + '%';
  box.style.height = (100 * h / frameHeight) + '%';
}

async function refresh() {
  let delay = 100;
  const request = new AbortController();
  const timeout = setTimeout(() => request.abort(), 1500);
  try {
    const query = lastPreviewId === undefined ? '' : `&after=${lastPreviewId}`;
    const response = await fetch('/capture?live=1' + query, {cache: 'no-store', signal: request.signal});
    const status = response.headers.get('X-PTL-Status');
    if (!response.ok || !status) throw new Error('Missing camera status');
    const d = JSON.parse(status);
    if (!d.running) {
      previousPreviewMs = undefined;
      lastPreviewIntervalMs = undefined;
      lastPreviewId = undefined;
      delay = 350;
    } else if (response.status === 200) {
      const nextUrl = URL.createObjectURL(await response.blob());
      document.getElementById('cam').src = nextUrl;
      document.getElementById('overlays').hidden = d.native !== true;
      if (d.native === true) {
        placeMatch('labelBox', d.labelBox);
        placeMatch('letterBox', d.letterBox);
      }
      if (previewUrl) URL.revokeObjectURL(previewUrl);
      previewUrl = nextUrl;
      const now = performance.now();
      if (previousPreviewMs !== undefined) lastPreviewIntervalMs = Math.round(now - previousPreviewMs);
      previousPreviewMs = now;
      lastPreviewId = d.frameId;
      delay = 25;
    } else {
      delay = 50;
    }
    renderStatus(d, lastPreviewIntervalMs);
  } catch (err) {
    document.getElementById('diag').textContent = 'Waiting for the camera preview…';
  } finally {
    clearTimeout(timeout);
    setTimeout(refresh, delay);
  }
}

refresh();

</script></body></html>

)rawliteral";

  httpd_resp_set_type(req, "text/html");
  return httpd_resp_sendstr(req, HTML);
}

static const size_t STATUS_JSON_BYTES = 512;

static void formatStatusJson(char* json, size_t size, const PreviewStatus& status, bool nativePreview) {
  const bool running = status.running;
  const int active = running ? status.active : -1;
  const DetectResult& res = status.result;
  char ptl[] = "NONE";
  if (active >= 0) {
    ptl[0] = PTL_LETTERS[active];
    ptl[1] = '\0';
  }
  snprintf(json, size,
           "{\"running\":%s,\"ptl\":\"%s\",\"led\":%d,\"gpio\":%d,\"iou\":%d,"
           "\"white\":%d,\"ms\":%lu,\"diag\":\"%s\",\"quality\":%d,\"frameId\":%lu,"
           "\"native\":%s,\"labelBox\":[%d,%d,%d,%d],\"letterBox\":[%d,%d,%d,%d]}",
           running ? "true" : "false", ptl, active + 1,
           active >= 0 ? LED_PINS[active] : 0, active >= 0 ? res.iouPct : 0,
           running ? res.whiteCount : 0, running ? status.frameMs : 0,
           running ? res.diag : "Camera stopped", g_jpegQuality,
           static_cast<unsigned long>(status.frameId), nativePreview ? "true" : "false",
           res.px0, res.py0, res.px1 - res.px0, res.py1 - res.py0,
           res.bx, res.by, res.bw, res.bh);
}

static esp_err_t handleCapture(httpd_req_t* req) {
  char query[64]{};
  char value[12];
  httpd_req_get_url_query_str(req, query, sizeof(query));
  const bool live = httpd_query_key_value(query, "live", value, sizeof(value)) == ESP_OK;
  const bool hasPrevious = httpd_query_key_value(query, "after", value, sizeof(value)) == ESP_OK;
  const uint32_t previous = hasPrevious ? strtoul(value, nullptr, 10) : 0;

  // The HTTP task owns its copy while encoding or sending. The camera can publish a newer frame.
  xSemaphoreTake(g_previewMutex, portMAX_DELAY);
  const PreviewStatus status = g_preview;
  const bool newFrame = !live || (status.running && status.ready && (!hasPrevious || previous != status.frameId));
  const bool native = newFrame && live && g_jpegQuality == STANDARD_PREVIEW_QUALITY && status.jpegLen > 0;
  if (newFrame) {
    memcpy(g_httpFrame, native ? g_previewJpeg : g_previewBuf, native ? status.jpegLen : FRAME_BYTES);
  }
  xSemaphoreGive(g_previewMutex);

  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  char json[STATUS_JSON_BYTES];
  if (live) {
    formatStatusJson(json, sizeof(json), status, native);
    httpd_resp_set_hdr(req, "X-PTL-Status", json);
    if (!newFrame) {
      httpd_resp_set_status(req, "204 No Content");
      return httpd_resp_send(req, nullptr, 0);
    }
  }

  if (native) {
    httpd_resp_set_type(req, "image/jpeg");
    return httpd_resp_send(req, reinterpret_cast<const char*>(g_httpFrame), status.jpegLen);
  }

  uint8_t* jpg = nullptr;
  size_t length = 0;
  if (!fmt2jpg(g_httpFrame, FRAME_BYTES, IMG_W, IMG_H, PIXFORMAT_RGB565, g_jpegQuality, &jpg, &length) ||
      !jpg || !length) {
    free(jpg);
    return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "JPEG encode failed");
  }
  httpd_resp_set_type(req, "image/jpeg");
  const esp_err_t sent = httpd_resp_send(req, reinterpret_cast<const char*>(jpg), length);
  free(jpg);
  return sent;
}

static esp_err_t handleStatus(httpd_req_t* req) {
  xSemaphoreTake(g_previewMutex, portMAX_DELAY);
  const PreviewStatus status = g_preview;
  xSemaphoreGive(g_previewMutex);
  char json[STATUS_JSON_BYTES];
  formatStatusJson(json, sizeof(json), status, false);
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  httpd_resp_set_type(req, "application/json");
  return httpd_resp_sendstr(req, json);
}

static esp_err_t handleControl(httpd_req_t* req) {
  char query[64];
  char value[16];
  CameraControl control{};
  if (httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
      httpd_query_key_value(query, "var", control.name, sizeof(control.name)) != ESP_OK ||
      httpd_query_key_value(query, "val", value, sizeof(value)) != ESP_OK) {
    return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Missing args");
  }
  control.value = atoi(value);
  if (strcmp(control.name, "quality") == 0) {
    g_jpegQuality = constrain(control.value, 20, 90);
  } else if (xQueueSend(g_cameraControls, &control, 0) != pdPASS) {
    httpd_resp_set_status(req, "503 Service Unavailable");
    return httpd_resp_sendstr(req, "Camera controls busy");
  }
  return httpd_resp_sendstr(req, "OK");
}

static void applyCameraControl(const CameraControl& control) {
  const char* var = control.name;
  const int val = control.value;
  sensor_t* s = esp_camera_sensor_get();

  if (strcmp(var, "cam_run") == 0) setCameraRunning(val != 0);
  else if (strcmp(var, "ae_level") == 0 && s) s->set_ae_level(s, val);
  else if (strcmp(var, "brightness") == 0 && s) s->set_brightness(s, val);
  else if (strcmp(var, "contrast") == 0 && s) s->set_contrast(s, val);
  else if (strcmp(var, "saturation") == 0 && s) s->set_saturation(s, val);
  else if (strcmp(var, "vflip") == 0 && s) s->set_vflip(s, val);
  else if (strcmp(var, "hmirror") == 0 && s) s->set_hmirror(s, val);
  else if (strcmp(var, "aec") == 0 && s) s->set_exposure_ctrl(s, val);
  else if (strcmp(var, "aec_value") == 0 && s) s->set_aec_value(s, val);
  else if (strcmp(var, "awb") == 0 && s) { s->set_whitebal(s, val); s->set_awb_gain(s, val); }
  else if (strcmp(var, "min_iou") == 0) g_minIouPct = constrain(val, 30, 80);
  else if (strcmp(var, "ink_drop") == 0) g_inkMinDrop = constrain(val, 15, 70);
  else if (strcmp(var, "relax_col") == 0) g_relaxedColor = (val != 0);
  else if (strcmp(var, "torch") == 0) {
    g_torchOn = (val != 0);
    digitalWrite(ONBOARD_LED_PIN, g_torchOn ? HIGH : LOW);
  }

  if (g_camRunning && strcmp(var, "cam_run") != 0) Serial.printf("[CTRL] %s = %d\n", var, val);
}

static bool startWebServer() {
  g_previewMutex = xSemaphoreCreateMutex();
  g_cameraControls = xQueueCreate(CAMERA_CONTROL_QUEUE_SIZE, sizeof(CameraControl));
  g_httpFrame = static_cast<uint8_t*>(ps_malloc(FRAME_BYTES));
  if (!g_previewMutex || !g_cameraControls || !g_httpFrame) return false;

  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.stack_size = 8192;
#if !CONFIG_FREERTOS_UNICORE && (ARDUINO_RUNNING_CORE == 0 || ARDUINO_RUNNING_CORE == 1)
  config.core_id = 1 - ARDUINO_RUNNING_CORE;
#endif
  config.max_open_sockets = 4;
  config.lru_purge_enable = true;
  config.recv_wait_timeout = 1;
  config.send_wait_timeout = 1;
  httpd_handle_t http = nullptr;
  if (httpd_start(&http, &config) != ESP_OK) return false;

  const httpd_uri_t routes[] = {
    {.uri = "/", .method = HTTP_GET, .handler = handleRoot},
    {.uri = "/capture", .method = HTTP_GET, .handler = handleCapture},
    {.uri = "/status", .method = HTTP_GET, .handler = handleStatus},
    {.uri = "/control", .method = HTTP_GET, .handler = handleControl},
  };
  for (const auto& route : routes) {
    if (httpd_register_uri_handler(http, &route) != ESP_OK) {
      httpd_stop(http);
      return false;
    }
  }
  return true;
}


// ============================================================================

// 9. CAMERA & WI-FI INIT

// ============================================================================

static bool initCamera() {

camera_config_t config{};

config.ledc_channel = LEDC_CHANNEL_0;

config.ledc_timer = LEDC_TIMER_0;

config.pin_d0 = Y2_GPIO_NUM;

config.pin_d1 = Y3_GPIO_NUM;

config.pin_d2 = Y4_GPIO_NUM;

config.pin_d3 = Y5_GPIO_NUM;

config.pin_d4 = Y6_GPIO_NUM;

config.pin_d5 = Y7_GPIO_NUM;

config.pin_d6 = Y8_GPIO_NUM;

config.pin_d7 = Y9_GPIO_NUM;

config.pin_xclk = XCLK_GPIO_NUM;

config.pin_pclk = PCLK_GPIO_NUM;

config.pin_vsync = VSYNC_GPIO_NUM;

config.pin_href = HREF_GPIO_NUM;

config.pin_sccb_sda = SIOD_GPIO_NUM;

config.pin_sccb_scl = SIOC_GPIO_NUM;

config.pin_pwdn = PWDN_GPIO_NUM;

config.pin_reset = RESET_GPIO_NUM;

config.xclk_freq_hz = 20000000;

config.pixel_format = PIXFORMAT_JPEG;

config.frame_size = FRAMESIZE_HVGA;

config.jpeg_quality = 12;

config.fb_count = 2;

config.fb_location = CAMERA_FB_IN_PSRAM;

config.grab_mode = CAMERA_GRAB_LATEST;
config.jpeg_buffer_size = CAMERA_JPEG_BYTES;



esp_err_t err = esp_camera_init(&config);
if (err == ESP_ERR_NOT_SUPPORTED) {
  config.pixel_format = PIXFORMAT_RGB565;
  config.fb_count = 1;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  err = esp_camera_init(&config);
}

if (err != ESP_OK) { Serial.printf("[ERROR] Camera init failed: 0x%x\n", err); return false; }
Serial.printf("[CAMERA] %dx%d %s capture\n", IMG_W, IMG_H,
              config.pixel_format == PIXFORMAT_JPEG ? "JPEG" : "RGB565");



sensor_t* s = esp_camera_sensor_get();

if (s) {

s->set_ae_level(s, -1);

s->set_contrast(s, 1);

s->set_saturation(s, 1);

s->set_whitebal(s, 1);

s->set_awb_gain(s, 1);

s->set_exposure_ctrl(s, 1);

s->set_aec2(s, 1);

s->set_hmirror(s, 1);

// Apply vertical flip once the sensor is producing frames after a cold boot.
camera_fb_t* startupFrame = esp_camera_fb_get();
if (startupFrame) esp_camera_fb_return(startupFrame);

const int vflipResult = s->set_vflip(s, 1);
Serial.printf("[CAMERA] Startup V-Flip result: %d\n", vflipResult);
}

return true;

}



static bool captureRgb565(uint8_t* out) {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) return false;

  bool ok = false;
  if (fb->width == IMG_W && fb->height == IMG_H && fb->len > 0) {
    if (fb->format == PIXFORMAT_JPEG) {
      esp_jpeg_image_cfg_t decoder{};
      decoder.indata = fb->buf;
      decoder.indata_size = fb->len;
      decoder.outbuf = out;
      decoder.outbuf_size = FRAME_BYTES;
      decoder.out_format = JPEG_IMAGE_FORMAT_RGB565;
      decoder.out_scale = JPEG_IMAGE_SCALE_0;
      // Match the camera's high-byte-first RGB565 layout used by the detector and preview encoder.
      decoder.flags.swap_color_bytes = 1;

      esp_jpeg_image_output_t image{};
      ok = esp_jpeg_decode(&decoder, &image) == ESP_OK && image.width == IMG_W &&
           image.height == IMG_H && image.output_len == FRAME_BYTES;
    } else if (fb->format == PIXFORMAT_RGB565 && fb->len >= FRAME_BYTES) {
      memcpy(out, fb->buf, FRAME_BYTES);
      ok = true;
    }
  }

  g_frameJpegLen = 0;
  if (ok && g_frameJpeg && fb->format == PIXFORMAT_JPEG && fb->len <= CAMERA_JPEG_BYTES) {
    memcpy(g_frameJpeg, fb->buf, fb->len);
    g_frameJpegLen = fb->len;
  }
  esp_camera_fb_return(fb);
  return ok;
}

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



// ============================================================================

// 10. SETUP & LOOP

// ============================================================================

void setup() {

Serial.begin(115200);

delay(800);

Serial.println("\n=== ESP32-S3 PTL Detector v3.3 Starting ===");



pinMode(ONBOARD_LED_PIN, OUTPUT);

digitalWrite(ONBOARD_LED_PIN, LOW);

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



if (!initCamera()) { Serial.println("[ERROR] Check camera ribbon and restart."); while (true) delay(1000); }



initWiFi();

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



if (!g_camRunning) { delay(25); return; }



unsigned long t0 = millis();

if (!captureRgb565(g_frameBuf)) {
  g_lastRes = DetectResult{};
  g_lastRes.ptlIdx = -1;
  snprintf(g_lastRes.diag, sizeof(g_lastRes.diag), "Camera frame unavailable");
  g_lastFrameMs = millis() - t0;
  updatePtlState(g_lastRes);
  publishPreview(false);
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
publishPreview(true);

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
