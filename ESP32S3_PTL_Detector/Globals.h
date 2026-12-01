#pragma once

// Shared runtime state, PSRAM buffers, and data types.

static bool g_camRunning = START_WITH_CAMERA_RUNNING;

static int g_whiteMinMaxCh = DEFAULT_WHITE_MIN_MAX_CHANNEL;

static int g_whiteMaxDiff = DEFAULT_WHITE_MAX_DIFFERENCE;

static int g_inkMinDrop = DEFAULT_INK_MIN_DROP;

static int g_minIouPct = DEFAULT_MIN_IOU_PERCENT;

static bool g_relaxedColor = START_WITH_RELAXED_COLOR;

static bool g_torchOn = START_WITH_TORCH_ON;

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

struct PtlGlyph {
  int16_t x0, y0, x1, y1; // Exclusive right and bottom edges
};
