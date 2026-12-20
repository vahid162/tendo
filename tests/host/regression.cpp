// Host-only tests. Use the actual state machines with fake devices and time.
#include "Touch.cpp"
#include "Demo.cpp"
#include "CareRequests.cpp"
#include "Reactions.cpp"
#include "Rfid.cpp"
#include "Eyes.cpp"

static void edge(uint32_t time, bool high) {
  tick = time;
  level = high;
  edgeHandler();
}
static void poll(uint32_t time) {
  tick = time;
  updateTouch(time);
}
#define CHECK(expr) do { if (!(expr)) return (__LINE__ % 256) ? __LINE__ : 255; } while (0)

static int checkIdleEyes() {
  // Idle animation must never paint PET cheeks or imitate its inward pose.
  uint32_t start = 1000;
  for (currentStage = 1; currentStage <= 3; ++currentStage) {
    for (int state = AUTO_LOOK; state <= AUTO_PLAY; ++state) {
      for (int variant = 0; variant < 4; ++variant) {
        startAutonomous(state, start);
        CHECK(autonomousState == state);
        autonomousVariant = variant;
        for (unsigned ms = 0; ms < autonomousDuration; ms += 34) {
          const uint32_t now = start + ms;
          poll(now);
          updateEyeTargets(now);
          updateEyeDynamics(0.034f);
          frame.circles = 0;
          drawFantasyEye(true, now);
          drawFantasyEye(false, now);
          CHECK(frame.circles == 0);
          CHECK(leftEye.targetX == rightEye.targetX);
          if (state == AUTO_SMILE) CHECK(leftEye.targetY == 0 && rightEye.targetY == 0);
          CHECK(reaction == R_NONE && !pendingPetVisual && !demoStarted);
        }
        start += autonomousDuration;
        cancelAutonomous();
      }
    }
  }
  // The blend decays over several frames after a happy food reaction.
  happyBlend = 1.0f;
  frame.circles = 0;
  drawFantasyEye(true, start);
  CHECK(frame.circles == 0);
  happyBlend = 0.0f;
  currentStage = 1;
  return 0;
}

static int checkCareEyes() {
  const uint32_t start = 100000;
  for (currentStage = 1; currentStage <= 3; ++currentStage) {
    for (int heart = 0; heart <= 1; ++heart) {
      startAutonomous(AUTO_WINK, start);
      blinkState = BLINK_CLOSED;
      blinkAmount = happyBlend = surpriseBlend = sleepClose = specialGlow = 1.0f;
      leftEye.y = rightEye.y = 15;
      hungerPromptStart = petRequestPromptStart = start;
      hungerPromptActive = !heart;
      petRequestPromptActive = heart;
      int initialX = 0;
      bool moved = false;
      for (uint32_t t = 0; t < 10000; t += 34) {
        const uint32_t now = start + t;
        idleX = t < 5000 ? -31.0f : 31.0f;
        idleY = 14;
        updateAutonomous(now);
        updateBlink(now);
        updateEyeTargets(now);
        updateEyeDynamics(0.034f);
        CHECK(autonomousState == AUTO_NONE && blinkState == BLINK_OPEN);
        for (int side = 0; side < 2; ++side) {
          frame = GFXcanvas16(FRAME_W, FRAME_H);
          drawFantasyEye(side, now);
          CHECK(frame.eyeW == 100 && frame.eyeH == 58 && !frame.masks);
          if (!side && !t) initialX = frame.eyeX;
          if (!side && frame.eyeX != initialX) moved = true;
          drawPetRequestOverlay(side, now);
          drawHungerFoodOverlay(side, now);
          CHECK(frame.circles > 0);
          CHECK(frame.iconTop - frame.glowBottom - 1 >= 7);
          CHECK(frame.iconBottom < FRAME_H - FACE_MARGIN);
        }
      }
      CHECK(moved);
      hungerPromptActive = petRequestPromptActive = false;
      updateAutonomous(start + 10000);
      updateBlink(nextBlink);
      CHECK(blinkState == BLINK_CLOSING);
      clearBlinkForExclusiveReaction();
    }
  }
  currentStage = 1;
  return 0;
}

static int checkChargerSleep() {
  setupDemoStorage();
  resetDemoState(0);
  reaction = R_NONE;
  settling = false;
  clearPendingUserVisuals();
  powerMv = 2550;
  tick = 0xffffff80u;
  setupChargerSense();
  CHECK(chargerMilliVolts() == 2550);
  updateChargerSense(tick + 225);
  CHECK(!sleepHeld());
  updateChargerSense(tick + 250);
  CHECK(sleepHeld() && chargerConnected() && !sleepTagPresent && reaction == R_SLEEP);
  powerMv = 0;
  updateChargerSense(500);
  powerMv = 2550;
  updateChargerSense(620);
  CHECK(chargerConnected() && !sleepWakeStart);
  updateEyeTargets(4000);
  CHECK(sleepCloseTarget == 1.0f);
  updateSleepPower(reactionStart + SLEEP_SETTLED_MS - 1);
  CHECK(frameIntervalMs() == FRAME_MS && cpuMHz == 240 && !clockChanges);
  updateSleepPower(reactionStart + SLEEP_SETTLED_MS);
  CHECK(frameIntervalMs() == 125 && cpuMHz == 80 && clockChanges == 1);
  handlePetEvent(4100);
  handleFoodEvent(1, 4200);
  CHECK(demoStarted && demoClockRunning && !visualCredits && !pendingPetVisual && !pendingFoodVisual);
  powerMv = 800;
  updateChargerSense(4300);
  powerMv = 1300;
  updateChargerSense(4600);
  updateChargerSense(4700);
  CHECK(chargerConnected() && !sleepWakeStart);
  powerMv = 0;
  updateChargerSense(4750);
  updateChargerSense(4975);
  CHECK(chargerConnected() && !sleepWakeStart);
  updateChargerSense(5000);
  CHECK(chargerConnected() && !sleepWakeStart);
  suspendRfid();
  updateReactionLed(5000);
  CHECK(rfid.poweredDown && !rfid.antenna && ledDuty == 0);
  const uint32_t before = getActiveElapsedMs(5000);
  pauseDemoForCharge(5000);
  CHECK(!demoClockRunning && getActiveElapsedMs(5200) == before);
  updateChargerSense(5225);
  CHECK(chargerConnected() && !sleepWakeStart);
  updateChargerSense(5250);
  CHECK(!chargerConnected() && sleepWakeStart == 5250);
  notifyUserInteraction(5250);
  CHECK(demoClockRunning && getActiveElapsedMs(5250) == before);
  resumeRfid();
  updateReactionLed(5250);
  CHECK(!rfid.poweredDown && rfid.antenna && ledDuty == LED_BASE_DUTY);
  updateSleepPower(5250);
  CHECK(cpuMHz == 240 && frameIntervalMs() == FRAME_MS && clockChanges == 2);
  powerMv = 2550;
  updateChargerSense(5300);
  powerMv = 1200;
  updateChargerSense(5350);
  updateChargerSense(5450);
  CHECK(!chargerConnected() && sleepWakeStart == 5250);
  powerMv = 1800;
  updateChargerSense(5500);
  updateChargerSense(5750);
  CHECK(sleepWakeStart == 0 && sleepHeld());
  updateReaction(7000);
  CHECK(reaction == R_SLEEP);
  handleSleepEvent(7100);
  setChargerConnected(false, 7200);
  CHECK(sleepTagPresent && !chargerConnected() && !sleepWakeStart);
  updateSleepPower(7200);
  CHECK(cpuMHz == 80 && frameIntervalMs() == SLEEP_FRAME_MS);
  setChargerConnected(true, 7300);
  releaseSleepTag(7400);
  CHECK(sleepHeld() && !sleepTagPresent && !sleepWakeStart);
  updateSleepPower(7400);
  CHECK(clockChanges == 3 && cpuMHz == 80);
  restoreAwakePower();  // OTA start
  CHECK(cpuMHz == 240 && frameIntervalMs() == FRAME_MS);
  updateSleepPower(7500);  // OTA failed, normal loop resumes
  CHECK(cpuMHz == 80 && frameIntervalMs() == SLEEP_FRAME_MS);
  const uint32_t eligible = activeRunStartMs + SLEEP_CREDIT_WINDOW_START_MS - savedActiveMs;
  updateChargerSense(eligible - 1);
  updateDemoClock(eligible - 1);
  updateSleepNeedState(eligible - 1);
  CHECK(demoClockRunning && !sleepCreditedThisStage());
  updateSleepNeedState(eligible);
  updateSleepNeedState(eligible + 100);
  CHECK(sleepCreditedThisStage() && visualCredits == 1);
  uint32_t unplug = 10000 + SLEEP_CREDIT_WINDOW_START_MS;
  setChargerConnected(false, unplug);
  updateSleepPower(unplug);
  CHECK(cpuMHz == 240 && frameIntervalMs() == FRAME_MS);
  updateReaction(unplug + SLEEP_WAKE_MS - 1);
  CHECK(reaction == R_SLEEP && !sleepHeld());
  updateReaction(unplug + SLEEP_WAKE_MS);
  CHECK(reaction == R_NONE);
  setChargerConnected(true, unplug + SLEEP_WAKE_MS + 10);
  CHECK(pendingSleepVisual);
  setChargerConnected(false, unplug + SLEEP_WAKE_MS + 100);
  CHECK(!pendingSleepVisual && !sleepHeld());

  // A real card holds sleep independently, cannot earn duplicate credit, and
  // must not wake Tando while the charger still owns the visual.
  uint32_t now = unplug + SLEEP_WAKE_MS + 1000;
  rfid.card = SLEEP_UID;
  updateRFID(now);
  CHECK(sleepTagPresent && reaction == R_SLEEP && sleepCreditedThisStage() && visualCredits == 1);
  setChargerConnected(true, now + 50);
  rfid.card = nullptr;
  updateRFID(now + 100);
  updateRFID(now + 700);
  CHECK(!sleepTagPresent && chargerConnected() && !sleepWakeStart);
  pendingCompletion = true;
  servicePendingSystemReaction(now + 800);
  CHECK(reaction == R_SLEEP && pendingCompletion);
  setChargerConnected(false, now + 900);
  updateReaction(now + 900 + SLEEP_WAKE_MS);
  servicePendingSystemReaction(now + 900 + SLEEP_WAKE_MS);
  CHECK(reaction == R_COMPLETE && !pendingCompletion);
  setChargerConnected(true, now + 3000);
  CHECK(pendingSleepVisual && reaction == R_COMPLETE);
  updateSleepPower(now + 6000);
  CHECK(cpuMHz == 240 && frameIntervalMs() == FRAME_MS);
  updateReaction(now + 8000);
  servicePendingUserReaction(now + 8300);
  CHECK(reaction == R_SLEEP && !pendingSleepVisual);
  reactionStart = 0xffffff80u;
  updateSleepPower(reactionStart + SLEEP_SETTLED_MS);
  CHECK(cpuMHz == 80);
  restoreAwakePower();
  return 0;
}

static int checkReaderRecovery() {
  for (uint32_t t = 20000; t < 30000; t += RFID_POLL_MS) updateRFID(t);
  CHECK(faults == 0 && recoveries == 0);
  rfid.antenna = false;
  updateRFID(30000);
  updateRFID(30080);
  CHECK(!resetPending);
  updateRFID(30160);
  CHECK(resetPending && recoveries == 1);
  updateRFID(30240);
  CHECK(!resetPending && rfid.antenna && rfid.initialized == 1);
  rfid.irq = 0;
  updateRFID(30320);
  updateRFID(30400);
  updateRFID(30480);
  CHECK(!resetPending && recoveries == 1);
  updateRFID(35160);
  CHECK(resetPending && recoveries == 2);
  updateRFID(35240);
  CHECK(!resetPending && rfid.irq == 1);
  rfid.card = SLEEP_UID;
  updateRFID(36000);
  CHECK(sleepTagPresent && reaction == R_SLEEP);
  const uint32_t start = reactionStart;
  rfid.selectError = true;
  updateRFID(41000);
  updateRFID(41600);
  updateRFID(41700);
  CHECK(sleepTagPresent && resetPending);
  updateRFID(41800);
  updateRFID(41900);
  CHECK(!resetPending && sleepTagPresent && reactionStart == start);
  rfid.version = 0xff;
  updateRFID(47000);
  updateRFID(47080);
  updateRFID(47160);
  CHECK(resetPending && recoveries == 4);
  suspendRfid();
  const unsigned oldPolls = polls;
  updateRFID(48000);
  CHECK(suspended && rfid.poweredDown && polls == oldPolls);
  rfid.version = 0x92;
  resumeRfid();
  CHECK(!resetPending && !suspended && rfid.antenna);
  rfid.card = nullptr;
  updateRFID(48100);
  updateRFID(48600);
  CHECK(!sleepTagPresent && sleepWakeStart == 48600);
  updateReaction(48600 + SLEEP_WAKE_MS);
  CHECK(reaction == R_NONE);
  return 0;
}

static int checkIntermittentReader() {
  // Start after checkReaderRecovery has released the card.
  const unsigned baseline = recoveries;
  uint32_t t = 60000;
  rfid.card = SLEEP_UID;
  updateRFID(t);
  CHECK(sleepHeld() && reaction == R_SLEEP);
  // Every third poll fails at SELECT. Empty-field timeouts between
  // failures used to prevent both recovery and release indefinitely.
  for (unsigned i = 1; i <= 15; ++i) {
    rfid.card = i % 3 == 0 ? FOOD1_UID : nullptr;
    rfid.selectError = true;
    updateRFID(t += 130);
    CHECK(sleepHeld() && !sleepWakeStart);
    CHECK(resetPending == (i == 15));
  }
  CHECK(recoveries == baseline + 1);
  updateRFID(t += 130);
  updateRFID(t += 130);
  CHECK(!sleepHeld() && sleepWakeStart && afterWake == Tag::Food1);
  updateReaction(t += SLEEP_WAKE_MS);
  updateRFID(t += 130);
  servicePendingUserReaction(t += 500);
  CHECK(reaction == R_FOOD && !pendingFoodVisual && afterWake == Tag::None);
  // Good reads of the same UID break the burst and never requeue food.
  for (unsigned i = 0; i < 100; ++i) {
    rfid.selectError = (i % 2 == 0);
    updateRFID(t += 100);
    CHECK(!resetPending && !pendingFoodVisual && recoveries == baseline + 1);
  }
  // Valid chip timer IRQ, but the receive speed is wrong.
  rfid.rxMode = 0x10;
  for (int i = 0; i < 3; ++i) updateRFID(t += 100);
  CHECK(resetPending && recoveries == baseline + 2);
  updateRFID(t += 100);
  updateRFID(t += 100);
  CHECK(!rfid.rxMode && !pendingFoodVisual && !resetPending);
  rfid.card = nullptr;
  updateRFID(t += 100);
  updateRFID(t += 600);
  CHECK(!latchedUid.size);
  // Sparse errors must expire even without a valid tag.
  for (int i = 0; i < 12; ++i) {
    rfid.irq = 0;
    updateRFID(t += 2000);
    rfid.irq = 1;
    updateRFID(t += 100);
    CHECK(!resetPending);
  }
  // Verify the burst window across millis() wrap and the reset cooldown.
  t = 0xfffffe00u;
  for (int i = 0; i < 9; ++i) {
    rfid.irq = i % 2;
    updateRFID(t += 100);
  }
  CHECK(resetPending && recoveries == baseline + 3);
  updateRFID(t += 100);
  rfid.reloadLow = 1;
  for (int i = 0; i < 48; ++i) updateRFID(t += 100);
  CHECK(!resetPending);
  updateRFID(t += 100);
  CHECK(resetPending && recoveries == baseline + 4);
  updateRFID(t += 100);
  updateRFID(t += 100);
  CHECK(!resetPending && rfid.reloadLow == 0xe8 && !latchedUid.size);
  return 0;
}

static int checkWakeWindow() {
  uint32_t t = 100000;
  const unsigned initial = faults;
  const unsigned oldWake = wakeErrors;
  const unsigned oldReads = reads;
  rfid.card = nullptr;
  rfid.malformed = true;
  rfid.wakeTicks = 540;  // Late empty frame around 13.5 ms.
  for (int i = 0; i < 50; ++i) updateRFID(t += 100);
  CHECK(faults == initial && reads == oldReads && !resetPending);
  CHECK(rfid.reloadHigh == 3 && rfid.reloadLow == 0xe8);
  rfid.wakeTicks = 12;
  updateRFID(t += 100);  // Early malformed frames must remain visible.
  CHECK(wakeErrors == oldWake + 1 && lastStatus == MFRC522::STATUS_ERROR);
  CHECK(lastFaultAt == t && rfid.reloadHigh == 3 && rfid.reloadLow == 0xe8);
  rfid.malformed = false;
  rfid.card = FOOD1_UID;
  updateRFID(t += 100);
  CHECK(reads == oldReads + 1 && faults == initial + 1);
  CHECK(faults == registerErrors + timerErrors + wakeErrors + selectErrors);
  rfid.card = nullptr;
  updateRFID(t += 100);
  updateRFID(t += 600);
  CHECK(!latchedUid.size);
  return 0;
}

int main() {
  setupDemoStorage();
  setupTouch();
  CHECK(edgeHandler && PET_MIN_MS == 500);
  int failure = checkIdleEyes();
  if (failure) return failure;
  failure = checkCareEyes();
  if (failure) return failure;
  tick = 0;
  setupTouch();
  edge(100, true);
  poll(165);
  edge(599, false);
  poll(1120);
  poll(1150);
  CHECK(reaction == R_NONE);

  // The actual falling edge is between polls.
  edge(1200, true);
  poll(1260);
  poll(1699);
  CHECK(reaction == R_NONE);
  edge(1700, false);
  poll(1720);
  CHECK(reaction == R_PET && visualCredits == 1);
  updateEyeTargets(3100);
  CHECK(leftEye.targetX > 10 && rightEye.targetX < -10);
  frame.circles = 0;
  drawFantasyEye(true, 3100);
  CHECK(frame.circles >= 4);
  poll(2250);
  edge(2260, true);
  poll(2310);
  poll(2759);
  CHECK(reactionStart == 1720);
  poll(2760);
  CHECK(reactionStart == 2760 && visualCredits == 1);
  poll(5000);
  CHECK(reactionStart == 2760);
  edge(5100, false);
  poll(5170);
  updateReaction(8200);

  CHECK(!userReactionCanStart(8439) && userReactionCanStart(8440));
  CHECK(userReactionCanStart(0x80010000u));
  beginReactionSettle(0xffffff80u);
  CHECK(!userReactionCanStart(111) && userReactionCanStart(112));

  rfid.card = SLEEP_UID;
  updateRFID(9000);
  CHECK(reaction == R_SLEEP && sleepTagPresent);
  edge(9010, true);
  poll(9080);
  updateRFID(9160);
  CHECK(reactionStart == 9000);
  rfid.card = nullptr;
  updateRFID(9240);
  rfid.card = FOOD1_UID;
  updateRFID(9480);
  CHECK(!sleepTagPresent && reaction == R_SLEEP);
  poll(10500);
  updateReaction(11180);
  updateRFID(11200);
  servicePendingUserReaction(11420);
  CHECK(reaction == R_FOOD && visualCredits == 2);
  poll(11500);
  CHECK(!pendingPetVisual);
  updateRFID(11600);
  CHECK(!pendingFoodVisual);
  rfid.card = FOOD2_UID;
  updateRFID(11680);
  CHECK(pendingFoodVisual == 2);
  edge(11700, false);
  poll(11760);
  edge(0xffffff00u, true);
  poll(0xffffff40u);
  poll(243);
  CHECK(!pendingPetVisual);
  poll(244);
  CHECK(pendingPetVisual);

  // Lose power before the journal or after each individual key write.
  reaction = R_NONE;
  for (int cut = 0; cut <= 12; ++cut) {
    resetDemoState(0);
    notifyUserInteraction(500);
    prefs.budget = cut;
    CHECK(registerCareCredit(CARE_PET_BIT, "PET", 700));
    setupDemoStorage();
    CHECK(visualCredits == (cut ? 1 : 0));
    CHECK(stageCareMask == (cut ? CARE_PET_BIT : 0));
    CHECK(!prefs.isKey("pending5"));
    CHECK(registerCareCredit(CARE_PET_BIT, "PET", 800) == (cut == 0));
    CHECK(visualCredits == 1);
  }
  prefs.putUInt("ver", 3);
  setupDemoStorage();
  CHECK(prefs.active == 1 && visualCredits == 0);
  CHECK(prefs.stores[0].fields[0] == 3 && prefs.stores[0].fields[3] == 1);
  rfid.card = nullptr;
  reaction = R_NONE;
  pendingPetVisual = false;
  failure = checkReaderRecovery();
  if (failure) return failure;
  failure = checkIntermittentReader();
  if (failure) return failure;
  failure = checkWakeWindow();
  if (failure) return failure;
  return checkChargerSleep();
}
