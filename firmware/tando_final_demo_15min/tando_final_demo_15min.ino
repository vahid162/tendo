#include <Arduino.h>
#include "Diagnostics.h"
#include <esp_system.h>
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
#define TANDO_VERSION_MINOR 16
#define TANDO_VERSION_PATCH 0
#define TANDO_VERSION "0.16.0-rc.1"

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
  setupWireless(TANDO_VERSION);
}

void loop() {
  updateWireless();
  uint32_t now = millis();

  // Serial test / presentation tools.
  updateChargerSense(now);
  updateSerial(now);

  // Update active demo timer + stage gates + NVS checkpoint.
  updateDemoClock(now);

  // Complete current reaction, then service system-priority events first,
  // followed by any coalesced user reaction that arrived while busy.
  updateReaction(now);
  servicePendingSystemReaction(now);
  servicePendingUserReaction(now);

  // Inputs.
  if ((now - lastTouchPoll) >= TOUCH_POLL_MS) {
    lastTouchPoll = now;
    updateTouch(now);
  }

  if ((now - lastRfidPoll) >= RFID_POLL_MS) {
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
}
