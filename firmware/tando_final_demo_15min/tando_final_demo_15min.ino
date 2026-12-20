#include <Arduino.h>
#include "Diagnostics.h"
#include <esp_system.h>
#include <esp_sleep.h>
#include "TandoConfig.h"
#include "Demo.h"
#include "Reactions.h"
#include "CareRequests.h"
#include "Eyes.h"
#include "Touch.h"
#include "Rfid.h"
#include "SerialCommands.h"
#include "Wireless.h"

#define TANDO_VERSION_MAJOR 0
#define TANDO_VERSION_MINOR 17
#define TANDO_VERSION_PATCH 1
#define TANDO_VERSION "0.17.1-rc.1"

// Tando firmware entry point; subsystem state is owned by its modules.
uint32_t lastFrame = 0;
uint32_t lastTouchPoll = 0;
uint32_t lastRfidPoll = 0;
uint32_t previousFrameTime = 0;

void setup() {
  Serial.setRxBufferSize(1024);
  Serial.begin(115200);
  delay(500);
  tandoLog.println("TANDO PRE-RELEASE v" TANDO_VERSION " | TTP223");
  tandoLog.printf("ESP reset reason=%d\n", (int)esp_reset_reason());

  randomSeed((uint32_t)esp_random());

  setupEyes();

  setupReactionLed();
  tandoLog.println("REACTION LED READY");

  setupTouch();
  setupChargerSense();
  setupRfid();
  setupDemoStorage();

  uint32_t now = millis();
  restoreDemoRuntime(now);

  chooseIdleLook(now);
  scheduleNextBlink(now);
  scheduleNextAutonomous(now);
  syncHungerRequestStage(now);
  syncPetRequestStage(now);
  previousFrameTime = now;

  tandoLog.println();
  tandoLog.println("============================================");
  tandoLog.print("TANDO FIRMWARE v");
  tandoLog.println(TANDO_VERSION);
  tandoLog.println("TANDO FINAL 30-MIN DEMO READY");
  tandoLog.println("No cat | 2 Food Tags | Persistent Sleep (Tag or Charger)");
  tandoLog.println("Interaction Manager + TTP223 PET + Progress Ring + NVS + LED Pulse");
  tandoLog.println("============================================");

  Serial.println("RFID MAP:");
  Serial.println("FOOD 1 = D6 68 15 AA");
  Serial.println("FOOD 2 = A6 F1 49 AA");
  Serial.println("SLEEP  = D3 26 56 09");

  printDemoStatus(now);
  printSerialHelp();
}

// Only the charge input and the timer are needed once the eyes close.
// Panel RAM retains the last frame without SPI traffic.
static bool chargePaused, frozenEyes, radioStarted, radioOff = true;
static uint32_t napCount;

static void chargeNap() {
  if (radioOff && esp_sleep_enable_timer_wakeup(CHARGER_NAP_US) == ESP_OK) {
    const esp_err_t result = esp_light_sleep_start();
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
    if (result == ESP_OK) {
      ++napCount;
      delay(1);  // Allow the RTOS idle task to run between sleep intervals.
      return;
    }
  }
  delay(CHARGER_POLL_MS);
}

static void syncChargeMode(uint32_t now) {
  if (chargerConnected() == chargePaused) return;
  chargePaused = chargerConnected();
  if (chargePaused) {
    napCount = 0;
    detachInterrupt(digitalPinToInterrupt(TOUCH_PIN));
    suspendRfid();
    updateReactionLed(now);
    radioOff = !radioStarted || suspendWireless();
    radioStarted = false;
    tandoLog.printf("CHARGE PAUSE wifiOff=%d rfid=off touch=off led=off\n", radioOff);
    return;
  }

  if (frozenEyes) notifyUserInteraction(now);
  frozenEyes = false;
  restoreAwakePower();
  resumeRfid();
  lastRfidPoll = millis();  // Give the RF field a full poll period to settle.
  setupTouch();             // A contact held through sleep needs a release.
  lastTouchPoll = millis();
  while (Serial.available()) Serial.read();  // Ignore commands sent while asleep.
  tandoLog.printf("CHARGE RESUME naps=%lu\n", (unsigned long)napCount);
}

void loop() {
  uint32_t now = millis();
  updateChargerSense(now);
  syncChargeMode(now);
  if (frozenEyes) {
    chargeNap();
    return;
  }
  if (!chargePaused) {
    // Defer Wi-Fi on a plugged-in cold boot until GPIO9 has been qualified.
    if (!radioStarted && now >= CHARGER_RESUME_MS && chargerMilliVolts() < CHARGER_ON_MV) {
      setupWireless(TANDO_VERSION);
      radioStarted = true;
    }
    if (radioStarted) {
      updateWireless();
      updateSerial(millis());
    }
  }
  now = millis();

  // Update active demo timer + stage gates + NVS checkpoint.
  updateDemoClock(now);

  // Complete current reaction, then service system-priority events first,
  // followed by any coalesced user reaction that arrived while busy.
  updateReaction(now);
  servicePendingSystemReaction(now);
  servicePendingUserReaction(now);

  // Inputs.
  if (!chargePaused && (now - lastTouchPoll) >= TOUCH_POLL_MS) {
    lastTouchPoll = now;
    updateTouch(now);
  }

  if (!chargePaused && (now - lastRfidPoll) >= RFID_POLL_MS) {
    lastRfidPoll = now;
    updateRFID(now);
  }

  servicePendingSystemReaction(now);
  servicePendingUserReaction(now);

  // SLEEP credit/request thresholds use only Stage-local Active Demo Time.
  // This runs after inputs so a sleep input at 06:00+ can resolve the need
  // in the same loop, and it never resumes the demo clock by itself.
  updateSleepNeedState(now);

  // Care Requests use a Stage-local wall-clock timeline. They can run while
  // Tando is idle or the Active Demo clock is paused. Stage/Need state still
  // controls quota, and Hunger/PET Request never overlap.
  updateHungerRequestScheduler(now);
  updatePetRequestScheduler(now);

  // Generic autonomous personality remains the lowest-priority eye behavior.
  updateAutonomous(now);

  // Micro idle gaze continues between larger personality expressions.
  if (reaction == R_NONE &&
      autonomousState == AUTO_NONE &&
      !sleepRequestPending &&
      (int32_t)(now - nextIdleLook) >= 0) {
    chooseIdleLook(now);
  }

  updateSleepPower(now);
  updateBlink(now);
  updateReactionLed(now);

  // ----------------------------------------------------------
  // Render interval cap. Actual throughput depends on SPI and rendering.
  // ----------------------------------------------------------
  const uint32_t frameMs = frameIntervalMs();
  if (now - lastFrame < frameMs) {
    if (frameMs == SLEEP_FRAME_MS) delay(2);  // Yield between polls, not for a whole frame.
    return;
  }

  lastFrame = now;
  updateEyeTargets(now);

  float dt = (float)(now - previousFrameTime) / 1000.0f;
  previousFrameTime = now;

  if (dt > 0.10f) dt = 0.10f;

  updateEyeDynamics(dt);

  renderDisplay(true, now);
  renderDisplay(false, now);
  if (chargePaused && reaction == R_SLEEP && now - reactionStart >= SLEEP_SETTLED_MS) {
    pauseDemoForCharge(now);
    frozenEyes = true;
    tandoLog.println("CHARGE STATIC EYES");
  }
}
