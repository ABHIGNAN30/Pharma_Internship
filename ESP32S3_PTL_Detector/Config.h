#pragma once

// Camera, GPIO, preview, and detector settings.

// Change the frame size, IMG_W, and IMG_H together. The center guide follows IMG_W.
// The preview page's printed dimensions are in WebServer.h.
static constexpr framesize_t CAMERA_FRAME_SIZE = FRAMESIZE_HVGA;
static const int IMG_W = 480;

static const int IMG_H = 320;

static const int IMG_PIXELS = IMG_W * IMG_H;
static const size_t FRAME_BYTES = IMG_PIXELS * 2;
static const size_t CAMERA_JPEG_BYTES = 128 * 1024;
static const int STANDARD_PREVIEW_QUALITY = 75;

// Camera sensor startup settings. Use 1 to enable mirror or flip, and 0 to disable it.
// Capture JPEG quality: smaller numbers mean less compression.
static constexpr int CAMERA_CAPTURE_JPEG_QUALITY = 12;
static constexpr int CAMERA_AE_LEVEL = -1;
static constexpr int CAMERA_CONTRAST = 1;
static constexpr int CAMERA_SATURATION = 1;
static constexpr int CAMERA_WHITE_BALANCE = 1;
static constexpr int CAMERA_AWB_GAIN = 1;
static constexpr int CAMERA_AUTO_EXPOSURE = 1;
static constexpr int CAMERA_AEC2 = 1;
static constexpr int CAMERA_H_MIRROR = 1;
static constexpr int CAMERA_V_FLIP = 1;

// Detector geometry and confirmation counts.
static const int PTL_SPLIT_X = IMG_W / 2;



static const int COARSE_STEP = 4;
static const int CW = IMG_W / COARSE_STEP;

static const int CH = IMG_H / COARSE_STEP;

static const int C_PIXELS = CW * CH;



static const int CONFIRM_ON_FRAMES = 2;

static const int CONFIRM_OFF_FRAMES = 3;

// Initial detector and camera-control values.
static constexpr bool START_WITH_CAMERA_RUNNING = true;
static constexpr int DEFAULT_WHITE_MIN_MAX_CHANNEL = 115;
static constexpr int DEFAULT_WHITE_MAX_DIFFERENCE = 72;
static constexpr int DEFAULT_INK_MIN_DROP = 26;
static constexpr int DEFAULT_MIN_IOU_PERCENT = 48;
static constexpr bool START_WITH_RELAXED_COLOR = false;
static constexpr bool START_WITH_TORCH_ON = false;

// ESP32-S3 camera pinout.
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

// LED output pins, A–F mapping, and output polarity.
static const int LED_PINS[6] = {

1, // LED 1 -> PTL A (Orange)

42, // LED 2 -> PTL B (Blue)

41, // LED 3 -> PTL C (Green)

38, // LED 4 -> PTL D (Purple)

47, // LED 5 -> PTL E (Yellow)

21 // LED 6 -> PTL F (Brown)

};



static const char PTL_LETTERS[6] = {'A', 'B', 'C', 'D', 'E', 'F'};

static const char* PTL_COLORS[6] = {"Orange", "Blue", "Green", "Purple", "Yellow", "Brown"};



#define LED_ACTIVE_LOW 0

// Either 240x320 ILI9341 SPI module uses this wiring.
// With the TFT enabled, GPIO2 is its reset and the board's torch is unavailable.
#define PTL_TFT_ENABLED 1
#define PTL_TFT_OFFLINE_ONLY 1 // Set to 0 if you also want the browser preview.
static constexpr int TFT_SCK = 39;
static constexpr int TFT_MOSI = 40;
static constexpr int TFT_DC = 14;
static constexpr int TFT_CS = 48;
static constexpr int TFT_RESET = 2;
static constexpr int TFT_ROTATION = 1; // 1 or 3 for landscape
static constexpr unsigned long TFT_FRAME_INTERVAL_MS = 500;
