#pragma once

// Recognition of the PTL No label and the colored A–F glyphs.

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

static bool hasFollowingBlueStroke(int left, int right, int top, int height, uint8_t blueInk) {
  // Require a substantial stroke next to the B before treating it as part
  // of a blue string. Isolated pixels in the margin do not count.
  const int middle = top + height / 2;
  const int bottom = top + height;
  int consecutive = 0;
  for (int x = left; x < right; x++) {
    int upper = 0, lower = 0;
    for (int y = top; y < middle; y++) upper += (g_inkMask[y * IMG_W + x] & blueInk) != 0;
    for (int y = middle; y < bottom; y++) lower += (g_inkMask[y * IMG_W + x] & blueInk) != 0;
    if (upper * 6 >= height && lower * 6 >= height) {
      if (++consecutive >= max(2, height / 20)) return true;
    } else {
      consecutive = 0;
    }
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
  // E has open gaps between its arms. A grid can match all three arms
  // but closes the gaps along its right edge.
  return topArmRows >= 2 && middleArmRows >= 2 && countGlyphOpenings(rows, 12) == 0;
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

static bool hasBottomArm(int x, int y, int w, int h, int inkLuma, int paperLuma) {
  // The separated mask can lose an E's bottom arm. Check the underlying
  // image to the right of the stem before accepting the shape as F.
  const int left = x + w * 55 / 100;
  const int right = x + w * 90 / 100;
  const int bottom = min(IMG_H, y + h + h / 16);
  const int limit = inkLuma + (paperLuma - inkLuma) / 3;
  int consecutive = 0;
  for (int yy = y + h * 3 / 4; yy < bottom; yy++) {
    int darkPixels = 0;
    for (int p = yy * IMG_W + left; p < yy * IMG_W + right; p++) {
      if (g_r[p] + 2 * g_g[p] + g_b[p] <= limit) darkPixels++;
    }
    if (darkPixels * 4 >= (right - left) * 3) {
      if (++consecutive >= max(2, h / 24)) return true;
    } else {
      consecutive = 0;
    }
  }
  return false;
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

static void detectPtlLabel(DetectResult& best, int textLimit, int rowTop, int rowBottom, bool rowRetry,
                           bool smallWorkstationRetry = false) {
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
  // The workstation display has a wider gap before "No" and angled strokes.
  static const uint16_t WORKSTATION_LABEL[12][3] = {
    {0x7E7F, 0x9801, 0xC600}, {0x7F7F, 0x9803, 0xE600},
    {0x770C, 0x1803, 0xE600}, {0x630C, 0x1803, 0xE63E},
    {0xE30C, 0x3803, 0xF667}, {0xE70C, 0x3803, 0x3E63},
    {0xFE0C, 0x3803, 0x3C63}, {0xFC1C, 0x3003, 0x1CE3},
    {0xE01C, 0x3003, 0x1CE3}, {0xE01C, 0x3803, 0x1C66},
    {0xC018, 0x3F03, 0x0C3C}, {0xC008, 0x1C00, 0x0000}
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
    const bool smallLabel = height <= 20;
    if (smallWorkstationRetry && !smallLabel) continue;
    const bool narrowLabel = w * 10 < height * 35;
    // The lowercase o is shorter than N. A numeral 0 usually reaches the cap line.
    const PtlGlyph& n = glyphs[group[3]];
    const PtlGlyph& o = glyphs[group[4]];
    if ((o.y1 - o.y0) * 100 > (n.y1 - n.y0) * 93) continue;
    const PtlGlyph& l = glyphs[group[2]];
    if (!narrowLabel && (l.x1 - l.x0) * 100 < (l.y1 - l.y0) * 24) continue;
    int intersection = 0, unionCount = 0;
    int workstationIntersection = 0, workstationUnion = 0;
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
        workstationIntersection += popcount16(bits & WORKSTATION_LABEL[ty][section]);
        workstationUnion += popcount16(bits | WORKSTATION_LABEL[ty][section]);
      }
    }

    const int score = (100 * intersection) / unionCount;
    // Accept more variation in the word's spacing in a confirmed letter row
    // only when each of the five individual glyphs matches more strongly.
    const int minWordScore = narrowLabel ? 57 : (rowRetry ? 56 : 64);
    const bool referenceMatch = !smallWorkstationRetry && score >= minWordScore;
    const int workstationScore = (100 * workstationIntersection) / workstationUnion;
    const int gapBeforeNo = n.x0 - l.x1;
    if (!referenceMatch &&
        (workstationScore < (smallLabel ? 55 : 58) || gapBeforeNo * 100 < height * (smallLabel ? 55 : 58))) continue;
    // Keep the original match preferred when both styles appear in one frame.
    const int rank = referenceMatch ? score + (narrowLabel ? 100 : 200) : workstationScore;
    if (rank <= bestRank) continue;
    const int minGlyphScore = referenceMatch ? (narrowLabel ? 60 : (rowRetry ? 52 : 45)) : (smallLabel ? 60 : 64);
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

const int labelBackground = ptlLabelBackground(0, IMG_H);
const int labelLimit = labelBackground * 56 / 100;
detectPtlLabel(best, labelLimit, 0, IMG_H, false);
if (best.px1 == 0) {
  // Small or blurred text can have lighter strokes. Retry with the same
  // five-glyph and frame-edge checks at a higher luminance cutoff.
  detectPtlLabel(best, labelBackground * 78 / 100, 0, IMG_H, false);
}
if (best.px1 == 0) {
  // At a distance the workstation text has fewer solid pixels after
  // downsampling. Use a lighter cutoff only for its small-label pattern.
  detectPtlLabel(best, labelBackground * 91 / 100, 0, IMG_H, false, true);
}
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
const uint8_t standardInk = 1, separatedInk = 2, blueInk = 4;
const int blueInkLimit = max(max(bgR, bgG), bgB) * 70 / 100;
int separatedInkCount = 0, blueInkCount = 0;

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
// Include lighter blue strokes that the dark-ink pass can split apart.
const bool blue = hasContrast && b <= blueInkLimit && b >= g + 4 && b >= r + 24;
g_inkMask[p] = (hasContrast && dropSpread >= 24 ? standardInk : 0) |
               (separated ? separatedInk : 0) | (blue ? blueInk : 0);
separatedInkCount += separated;
blueInkCount += blue;

g_inkId[p] = 0;

}

}



// Retry with separated ink, then with the blue-only mask for B.
for (int ink = standardInk; ink <= blueInk; ink <<= 1) {
  if (ink != standardInk) {
    if (best.ptlIdx >= 0) break;
    if ((ink == separatedInk ? separatedInkCount : blueInkCount) < 24) continue;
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

          if (bestK >= 0 && (ink != blueInk || bestK == 1)) {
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
              if (bestK == 1) {
                const int neighborEnd = min(maxX + 1, rx0 + iw * 2 / 3);
                structOk = hasBShape(candRows) && !hasFollowingBlueStroke(rx0, neighborEnd, iyMin, ih, blueInk);
              }
              if (bestK == 3) structOk = hasDShape(candRows);
              if (bestK == 4) structOk = hasEShape(candRows);
              if (bestK == 5) {
                structOk = hasFShape(candRows, bestIou) &&
                    !hasBottomArm(ixMin, iyMin, iw, ih, avgR + 2 * avgG + avgB, bgR + 2 * bgG + bgB);
              }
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
    if (best.px1 == 0 && (best.ptlIdx == 1 || best.ptlIdx == 2)) {
      // Retry faint PTL No strokes after confirming a blue B or green C.
      detectPtlLabel(best, background * 73 / 100, rowTop, rowBottom, true);
    }
    // Blur on the original card can bridge the gaps between P, T and L.
    // Try the darker cores of the strokes in the confirmed letter's row.
    if (best.px1 == 0) detectPtlLabel(best, background * 46 / 100, rowTop, rowBottom, true);
    if (best.px1 == 0) detectPtlLabel(best, background * 52 / 100, rowTop, rowBottom, true);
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
