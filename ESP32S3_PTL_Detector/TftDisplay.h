#pragma once

#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Fonts/FreeSans9pt7b.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <string.h>

namespace PtlTft {

static Adafruit_ILI9341 display(&SPI, TFT_DC, TFT_CS, TFT_RESET);

static constexpr int ScreenWidth = 320;
static constexpr int ScreenHeight = 240;
static constexpr int PreviewWidth = 276;
static constexpr int PreviewHeight = 184;
static constexpr int PreviewX = (ScreenWidth - PreviewWidth) / 2;
static constexpr int RowsPerTransfer = 8;
static constexpr int ResultTop = 216;
static constexpr int LabelX = 12;
static constexpr int CharacterX = 116;
static constexpr int ColorX = 220;
static constexpr int HeadingBaseline = 198;
static constexpr int ValueBaseline = 213;
static constexpr int ResultBaseline = 235;
static constexpr uint16_t Background = 0x1106;
static constexpr uint16_t Heading = 0xC638;
static constexpr uint16_t Divider = 0x3A8D;
static constexpr uint16_t Positive = 0x3FE2;
static constexpr uint16_t Negative = 0xFD53;
static constexpr uint16_t Muted = 0x9D78;
static constexpr uint16_t ActiveResult = 0x198A;
static constexpr uint16_t IdleResult = 0x2188;
static constexpr uint16_t Text = 0xF7BF;
static constexpr uint16_t ActivePtl = 0x3FE2;
static constexpr uint16_t ActiveLed = 0xFFFF;
static constexpr uint16_t LetterOutline = 0xFDC9;

struct Checks {
  bool labelFound;
  char character = '\0';
  bool colorMatches = false;
};

static Checks cameraChecks(const DetectResult& result) {
  Checks checks{result.px1 > result.px0};
  if (result.ptlIdx >= 0 && result.ptlIdx < 6) {
    checks.character = PTL_LETTERS[result.ptlIdx];
    checks.colorMatches = true;
    return checks;
  }

  // The detector reports a right-only match or a wrong-color candidate
  // in its diagnostics. Read those cases without changing recognition.
  const bool rightOnly = result.bw > 0 && strncmp(result.diag, "Found ", 6) == 0;
  const bool wrongColor = strncmp(result.diag, "Shape ", 6) == 0 &&
                         strstr(result.diag, " WRONG COLOR ") != nullptr;
  if ((rightOnly || wrongColor) && result.diag[6] >= 'A' && result.diag[6] <= 'F') {
    checks.character = result.diag[6];
    checks.colorMatches = rightOnly;
  }
  return checks;
}

static void drawText(int x, int baseline, uint16_t color, const char* text) {
  display.setTextColor(color);
  display.setCursor(x, baseline);
  display.print(text);
}

static void drawStatus(const Checks& checks, int active) {
  static Checks shown{};
  static int shownActive = -2;
  if (active == shownActive && checks.labelFound == shown.labelFound &&
      checks.character == shown.character && checks.colorMatches == shown.colorMatches) {
    return;
  }
  shown = checks;
  shownActive = active;

  display.fillRect(0, PreviewHeight, ScreenWidth, ResultTop - PreviewHeight, Background);
  display.drawFastHLine(0, PreviewHeight, ScreenWidth, Divider);
  display.drawFastVLine(104, PreviewHeight + 5, 23, Divider);
  display.drawFastVLine(208, PreviewHeight + 5, 23, Divider);
  display.setFont(&FreeSans9pt7b);
  drawText(LabelX, HeadingBaseline, Heading, "PTL No");
  drawText(CharacterX, HeadingBaseline, Heading, "Character");
  drawText(ColorX, HeadingBaseline, Heading, "Color match");

  display.setFont(&FreeSansBold9pt7b);
  const char character[] = {checks.character, '\0'};
  drawText(LabelX, ValueBaseline, checks.labelFound ? Positive : Negative, checks.labelFound ? "YES" : "NO");
  drawText(CharacterX, ValueBaseline, checks.character ? Positive : Muted, checks.character ? character : "--");
  const char* colorValue = checks.colorMatches ? "YES" : "NO";
  const uint16_t colorInk = checks.colorMatches ? Positive : Negative;
  drawText(ColorX, ValueBaseline, checks.character ? colorInk : Muted, checks.character ? colorValue : "--");

  display.fillRect(0, ResultTop, ScreenWidth, ScreenHeight - ResultTop, active >= 0 ? ActiveResult : IdleResult);
  display.drawFastHLine(0, ResultTop, ScreenWidth, Divider);
  display.setFont(&FreeSansBold12pt7b);
  if (active >= 0) {
    display.setTextColor(ActivePtl);
    display.setCursor(LabelX, ResultBaseline);
    display.printf("PTL %c", PTL_LETTERS[active]);
    display.setTextColor(ActiveLed);
    display.setCursor(190, ResultBaseline);
    display.printf("LED %d ON", active + 1);
  } else {
    drawText(LabelX, ResultBaseline, Text, "ALL LEDs OFF");
  }
}

enum class View { None, Starting, Live, Stopped, Unavailable };
static View view = View::None;

static void showMessage(View nextView, const char* message, int active = -1) {
  if (view != nextView) {
    display.fillRect(0, 0, ScreenWidth, PreviewHeight, ILI9341_BLACK);
    display.setFont(&FreeSansBold12pt7b);
    int16_t left, top;
    uint16_t width, height;
    display.getTextBounds(message, 0, 0, &left, &top, &width, &height);
    drawText((ScreenWidth - width) / 2 - left, (PreviewHeight - height) / 2 - top, Text, message);
    view = nextView;
  }
  drawStatus(Checks{}, active);
}

static void begin() {
  SPI.begin(TFT_SCK, -1, TFT_MOSI, TFT_CS);
  display.begin(32000000);
  display.setRotation(TFT_ROTATION);
  display.setTextSize(1);
  display.setTextWrap(false);
  display.fillScreen(ILI9341_BLACK);
  showMessage(View::Starting, "Starting camera...");
}

static void update(const uint8_t* frame, const DetectResult& result, int active) {
  drawStatus(cameraChecks(result), active);

  static unsigned long lastFrame = 0;
  const unsigned long now = millis();
  if (view == View::Live && now - lastFrame < TFT_FRAME_INTERVAL_MS) return;
  view = View::Live;
  lastFrame = now;

  // Recolor only the existing letter outline for the TFT preview.
  const int left = max(0, result.bx);
  const int right = min(IMG_W - 1, result.bx + result.bw - 1);
  const int top = max(0, result.by);
  const int bottom = min(IMG_H - 1, result.by + result.bh - 1);
  const bool hasOutline = result.bw > 0 && right > left && bottom > top;

  static uint16_t pixels[PreviewWidth * RowsPerTransfer];
  display.startWrite();
  display.setAddrWindow(PreviewX, 0, PreviewWidth, PreviewHeight);
  for (int firstY = 0; firstY < PreviewHeight; firstY += RowsPerTransfer) {
    for (int row = 0; row < RowsPerTransfer; ++row) {
      const int y = (firstY + row) * IMG_H / PreviewHeight;
      const uint8_t* source = frame + y * IMG_W * 2;
      const bool outlineRow = hasOutline && y >= top && y <= bottom;
      for (int x = 0; x < PreviewWidth; ++x) {
        const int sourceX = x * IMG_W / PreviewWidth;
        const int offset = sourceX * 2;
        const uint16_t color = (uint16_t(source[offset]) << 8) | source[offset + 1];
        const bool onLetterOutline = color == ILI9341_GREEN && outlineRow &&
            sourceX >= left && sourceX <= right &&
            (sourceX == left || sourceX == right || y == top || y == bottom);
        pixels[row * PreviewWidth + x] = onLetterOutline ? LetterOutline : color;
      }
    }
    display.writePixels(pixels, PreviewWidth * RowsPerTransfer);
  }
  display.endWrite();
}

} // namespace PtlTft
