#pragma once

// LED changes, detection confirmation, and Serial messages.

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
