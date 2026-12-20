#include "Touch.h"
#include "Diagnostics.h"
#include "TandoConfig.h"
#include "Reactions.h"

namespace {
bool rawHigh, stableHigh, waitForRelease, cooling;
uint32_t rawSince, holdSince, lastPet;

// Capture the edge time even while SPI is busy sending a frame. Keep the
// decision, debouncing, logging and reaction outside interrupt context.
portMUX_TYPE edgeLock = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t edgeAt;
volatile bool edgeHigh;

void ARDUINO_ISR_ATTR captureTouchEdge() {
  portENTER_CRITICAL_ISR(&edgeLock);
  edgeHigh = digitalRead(TOUCH_PIN) == HIGH;
  edgeAt = millis();
  portEXIT_CRITICAL_ISR(&edgeLock);
}

bool blockedBySleep() {
  return reaction == R_SLEEP || pendingSleepVisual;
}
}

void printTouchDiagnostics(uint32_t now) {
  tandoLog.printf("TTP223 GPIO%d raw=%s stable=%s hold=%lu ms releaseRequired=%u sleep=%u\n",
                TOUCH_PIN, digitalRead(TOUCH_PIN) ? "HIGH" : "LOW",
                stableHigh ? "HIGH" : "LOW",
                (unsigned long)(stableHigh ? now - holdSince : 0),
                unsigned(waitForRelease), unsigned(blockedBySleep()));
}

void setupTouch() {
  pinMode(TOUCH_PIN, INPUT_PULLDOWN);
  rawHigh = stableHigh = digitalRead(TOUCH_PIN) == HIGH;
  waitForRelease = rawHigh;
  rawSince = holdSince = millis();
  cooling = false;
  edgeHigh = rawHigh;
  edgeAt = rawSince;
  attachInterrupt(digitalPinToInterrupt(TOUCH_PIN), captureTouchEdge, CHANGE);
  tandoLog.printf("TTP223 input configured: momentary HIGH, hold %lu ms, release to repeat\n",
                (unsigned long)PET_MIN_MS);
  if (waitForRelease) tandoLog.println("HIGH at startup: release the pad before testing.");
  printTouchDiagnostics(rawSince);
}

void updateTouch(uint32_t now) {
  portENTER_CRITICAL(&edgeLock);
  const uint32_t sampled = millis();
  const bool high = digitalRead(TOUCH_PIN) == HIGH;
  // Polling also covers a change during setup or an unavailable interrupt.
  if (edgeHigh != high) {
    edgeAt = sampled;
    edgeHigh = high;
  }
  const uint32_t changed = edgeAt;
  portEXIT_CRITICAL(&edgeLock);

  const bool falling = rawHigh && !high;
  const uint32_t heldAtRelease = changed - holdSince;
  const bool validEnd = falling && stableHigh && heldAtRelease >= PET_MIN_MS;
  if (high != rawHigh || rawSince != changed) {
    rawHigh = high;
    rawSince = changed;
    if (high) holdSince = changed;
  }
  if (cooling && sampled - lastPet >= COOLDOWN_MS) cooling = false;

  const bool settled = sampled - rawSince >= DEBOUNCE_MS;
  if (settled && stableHigh != rawHigh) {
    stableHigh = rawHigh;
    tandoLog.println(stableHigh ? "TTP223 HIGH" : "TTP223 LOW");
  }

  // A falling edge exactly at the hold threshold also completes the hold. Do not
  // include any part of the LOW debounce interval in the measured time.
  if (blockedBySleep()) {
    if (rawHigh || stableHigh) waitForRelease = true;
  } else if (!waitForRelease && !cooling &&
             (validEnd || (high && stableHigh && sampled - holdSince >= PET_MIN_MS))) {
    waitForRelease = true;
    cooling = true;
    lastPet = sampled;
    tandoLog.printf("TTP223 PET hold=%lu ms\n",
                  (unsigned long)(validEnd ? heldAtRelease : sampled - holdSince));
    handlePetEvent(now);
  }
  if (!rawHigh && settled) waitForRelease = false;
}
