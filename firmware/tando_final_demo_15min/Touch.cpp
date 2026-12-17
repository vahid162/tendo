#include "Touch.h"
#include "TandoConfig.h"
#include "Reactions.h"

namespace {
bool rawHigh, stableHigh, waitForRelease, cooling;
uint32_t rawSince, holdSince, lastPet;

bool blockedBySleep() {
  return reaction == R_SLEEP || pendingSleepVisual;
}
}

void printTouchDiagnostics(uint32_t now) {
  Serial.printf("TTP223 GPIO%d raw=%s stable=%s hold=%lu ms releaseRequired=%u sleep=%u\n",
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
  Serial.println("TTP223 input configured: momentary HIGH, hold 1000 ms, release to repeat");
  if (waitForRelease) Serial.println("HIGH at startup: release the pad before testing.");
  printTouchDiagnostics(rawSince);
}

void updateTouch(uint32_t now) {
  const bool high = digitalRead(TOUCH_PIN) == HIGH;
  if (high != rawHigh) {
    rawHigh = high;
    rawSince = now;
  }
  if (cooling && now - lastPet >= COOLDOWN_MS) cooling = false;

  const bool settled = now - rawSince >= DEBOUNCE_MS;
  if (settled && stableHigh != rawHigh) {
    stableHigh = rawHigh;
    if (stableHigh) holdSince = rawSince;  // Include the confirmed rising edge.
    Serial.println(stableHigh ? "TTP223 HIGH" : "TTP223 LOW");
  }

  // A debounced release re-arms even during cooldown. Never carry a hold
  // from sleep into wake, including a press still being debounced at wake.
  if (!rawHigh && settled) waitForRelease = false;
  if (blockedBySleep()) {
    if (rawHigh || stableHigh) waitForRelease = true;
    return;
  }
  // Do not count the falling-edge debounce interval as extra hold time.
  if (!rawHigh || !stableHigh || waitForRelease || cooling) return;
  if (now - holdSince < PET_MIN_MS) return;

  waitForRelease = true;
  cooling = true;
  lastPet = now;
  Serial.printf("TTP223 PET hold=%lu ms\n", (unsigned long)(now - holdSince));
  handlePetEvent(now);
}
