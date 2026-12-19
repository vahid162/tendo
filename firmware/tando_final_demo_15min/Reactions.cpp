#include "Reactions.h"
#include "Diagnostics.h"
#include "TandoConfig.h"
#include "Demo.h"
#include "CareRequests.h"
#include "Eyes.h"
#include <esp_arduino_version.h>
#include <math.h>
#ifdef ARDUINO_ARCH_ESP32
#include <driver/rtc_io.h>
#endif

// Owns exclusive real/system reactions, pending visuals, Sleep, and LED feedback.

// Local declarations replace Arduino-generated prototypes.
static void setReactionLedDuty(uint8_t duty);
static void triggerLedPulse(uint8_t peak, uint8_t repeats, uint32_t now);
static void beginReactionSettle(uint32_t now);
static bool reactionIsSystemPriority();
static void clearPendingUserVisuals();
static void startPetReaction(uint32_t now);
static void startFoodReaction(uint32_t now);
static void startSleepReaction(uint32_t now);
static void startConfusedReaction(uint32_t now);
static void startUnlockReaction(uint8_t stageNumber, uint32_t now);
static void startCompletionReaction(uint32_t now);
static void finishReaction(uint32_t now);

uint8_t pendingUnlockMask = 0;
bool pendingCompletion = false;
static bool ledPulseActive = false;
static uint32_t ledPulseStart = 0;
static uint8_t ledPulsePeak = LED_REACTION_PEAK;
static uint8_t ledPulseRepeats = 1;

void setReactionLedDuty(uint8_t duty) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(REACTION_LED_PIN, duty);
#else
  ledcWrite(LED_PWM_OLD_CHANNEL, duty);
#endif
}

void setupReactionLed() {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  bool ok = ledcAttach(REACTION_LED_PIN, LED_PWM_FREQ, LED_PWM_RES_BITS);
  if (!ok) {
    tandoLog.println("WARNING: LED PWM attach failed");
  }
#else
  ledcSetup(LED_PWM_OLD_CHANNEL, LED_PWM_FREQ, LED_PWM_RES_BITS);
  ledcAttachPin(REACTION_LED_PIN, LED_PWM_OLD_CHANNEL);
#endif

  setReactionLedDuty(LED_BASE_DUTY);
}

void triggerLedPulse(uint8_t peak, uint8_t repeats, uint32_t now) {
  if (peak < LED_BASE_DUTY) peak = LED_BASE_DUTY;
  if (repeats < 1) repeats = 1;

  ledPulsePeak = peak;
  ledPulseRepeats = repeats;
  ledPulseStart = now;
  ledPulseActive = true;
}

void updateReactionLed(uint32_t now) {
  if (chargerConnected()) {
    ledPulseActive = false;
    setReactionLedDuty(0);
    return;
  }
  uint8_t duty = LED_BASE_DUTY;

  if (ledPulseActive) {
    uint32_t elapsed = now - ledPulseStart;
    uint32_t total = (uint32_t)ledPulseRepeats * LED_CYCLE_MS;

    if (elapsed >= total) {
      ledPulseActive = false;
      duty = LED_BASE_DUTY;
    } else {
      uint32_t phase = elapsed % LED_CYCLE_MS;
      float level = 0.0f;

      if (phase < LED_ATTACK_MS) {
        level = smoothStep((float)phase / (float)LED_ATTACK_MS);
      } else if (phase < LED_ATTACK_MS + LED_HOLD_MS) {
        level = 1.0f;
      } else if (phase < LED_ATTACK_MS + LED_HOLD_MS + LED_RELEASE_MS) {
        uint32_t releasePhase = phase - LED_ATTACK_MS - LED_HOLD_MS;
        level = 1.0f - smoothStep((float)releasePhase / (float)LED_RELEASE_MS);
      } else {
        level = 0.0f;
      }

      float out = (float)LED_BASE_DUTY + ((float)ledPulsePeak - (float)LED_BASE_DUTY) * level;
      if (out < 0.0f) out = 0.0f;
      if (out > 255.0f) out = 255.0f;
      duty = (uint8_t)out;
    }
  }

  setReactionLedDuty(duty);
}

bool sleepTagPresent = false;
static bool externalPower = false;
bool chargerConnected() { return externalPower; }
bool sleepHeld() { return sleepTagPresent || externalPower; }

// Run only from the Arduino loop, between SPI transactions. The OTA start
// callback also runs there and restores the normal clock before writing flash.
static bool reducedPower;
static uint32_t awakeMHz;

uint32_t frameIntervalMs() {
  return reducedPower ? SLEEP_FRAME_MS : FRAME_MS;
}

static void setSleepPower(bool reduce) {
  if (reducedPower == reduce) return;
  if (reduce) awakeMHz = getCpuFrequencyMhz();
  reducedPower = reduce;
  const uint32_t target = reduce ? SLEEP_CPU_MHZ : awakeMHz;
  const bool ok = setCpuFrequencyMhz(target);
  tandoLog.printf("POWER %s cpu=%luMHz frameMs=%lu clockOk=%d\n",
                  reduce ? "SLEEP" : "NORMAL", (unsigned long)getCpuFrequencyMhz(),
                  (unsigned long)frameIntervalMs(), ok);
}

void restoreAwakePower() { setSleepPower(false); }

void updateSleepPower(uint32_t now) {
  setSleepPower(reaction == R_SLEEP && sleepHeld() &&
                now - reactionStart >= SLEEP_SETTLED_MS);
}
uint32_t sleepWakeStart = 0;
Reaction reaction = R_NONE;
uint32_t reactionStart = 0;
static bool foodBlinkTriggered = false;
bool pendingPetVisual = false;
uint8_t pendingFoodVisual = 0;
bool pendingConfusedVisual = false;
bool pendingSleepVisual = false;
static bool settling = false;
static uint32_t settleStartedAt = 0;

bool userReactionCanStart(uint32_t now) {
  if (settling && now - settleStartedAt >= REACTION_SETTLE_MS) settling = false;
  return !settling;
}

void beginReactionSettle(uint32_t now) {
  settleStartedAt = now;
  settling = true;
  blinkState = BLINK_OPEN;
  blinkAmount = 0.0f;
  scheduleNextBlink(now);
}

bool reactionIsBusy() {
  return reaction != R_NONE;
}

bool reactionIsSystemPriority() {
  return reaction == R_UNLOCK2 ||
         reaction == R_UNLOCK3 ||
         reaction == R_COMPLETE;
}

void clearBlinkForExclusiveReaction() {
  blinkState = BLINK_OPEN;
  blinkAmount = 0.0f;
  blinkStart = 0;
}

void clearPendingUserVisuals() {
  pendingPetVisual = false;
  pendingFoodVisual = 0;
  pendingConfusedVisual = false;
  pendingSleepVisual = false;
}

void startPetReaction(uint32_t now) {
  // A second valid PET is allowed to restart/refresh the PET animation.
  // Other atomic reactions still keep their priority and are not interrupted.
  if (reactionIsBusy() && reaction != R_PET) return;

  reaction = R_PET;
  reactionStart = now;

  // PET should read immediately as a deliberate affectionate look.
  // Cancel an incidental idle blink so the first part of the reaction
  // is not hidden by a blink that happened to start at the same moment.
  blinkState = BLINK_OPEN;
  blinkAmount = 0.0f;
  blinkStart = 0;
  nextBlink = now + 5600UL + (uint32_t)random(0, 1800);

  tandoLog.println("PET REACTION - CLEAR AFFECTIONATE UP LOOK");
}

void startFoodReaction(uint32_t now) {
  if (reactionIsBusy()) return;
  clearBlinkForExclusiveReaction();
  reaction = R_FOOD;
  reactionStart = now;
  foodBlinkTriggered = false;
  tandoLog.println("FOOD REACTION");
}

void startSleepReaction(uint32_t now) {
  if (reactionIsBusy()) return;

  clearBlinkForExclusiveReaction();
  reaction = R_SLEEP;
  reactionStart = now;
  sleepWakeStart = 0;

  tandoLog.println("SLEEP STATE ENTERED");
}

static void releaseSleepIfIdle(uint32_t now) {
  if (sleepHeld()) return;
  pendingSleepVisual = false;
  if (reaction != R_SLEEP || sleepWakeStart != 0) return;
  sleepWakeStart = now;
  tandoLog.println("SLEEP RELEASED -> WAKE UP");
}

void releaseSleepTag(uint32_t now) {
  sleepTagPresent = false;
  releaseSleepIfIdle(now);
}

void startConfusedReaction(uint32_t now) {
  if (reactionIsBusy()) return;
  clearBlinkForExclusiveReaction();
  reaction = R_CONFUSED;
  reactionStart = now;
  tandoLog.println("UNKNOWN RFID -> FRIENDLY CONFUSED REACTION");
}

void startUnlockReaction(uint8_t stageNumber, uint32_t now) {
  if (reactionIsBusy()) return;

  cancelAutonomous();
  clearBlinkForExclusiveReaction();

  if (stageNumber == 2) {
    reaction = R_UNLOCK2;
    reactionStart = now;
    triggerLedPulse(LED_STAGE_PEAK, 2, now);
    tandoLog.println("*** STAGE 2 UNLOCK ***");
  } else if (stageNumber == 3) {
    reaction = R_UNLOCK3;
    reactionStart = now;
    triggerLedPulse(LED_STAGE_PEAK, 2, now);
    tandoLog.println("*** STAGE 3 UNLOCK ***");
  }
}

void startCompletionReaction(uint32_t now) {
  if (reactionIsBusy()) return;

  cancelAutonomous();
  clearBlinkForExclusiveReaction();
  reaction = R_COMPLETE;
  reactionStart = now;
  triggerLedPulse(LED_COMPLETE_PEAK, 3, now);
  tandoLog.println();
  tandoLog.println("====================================");
  tandoLog.println("TANDO DEMO COMPLETE - PROGRESS LOCKED");
  printProgressState();
  tandoLog.println("Progress is now locked. Reactions remain active.");
  tandoLog.println("====================================");
}

void handlePetEvent(uint32_t now) {
  // PET is intentionally disabled while sleeping. This prevents capacitive
  // noise or a hand resting on the enclosure from earning hidden PET credit.
  if (reaction == R_SLEEP || pendingSleepVisual) {
    tandoLog.println("PET IGNORED - SLEEP ACTIVE");
    return;
  }

  // Real PET feedback owns the screen immediately. If Hunger was requesting
  // food, hide it now and retry only after the PET reaction if still needed.
  if (hungerPromptActive) {
    interruptTrackedHungerPromptForRetry(now);
  }
  satisfyPetRequestNeedForStage(now);
  interruptAutonomousForInteraction(now);
  notifyUserInteraction(now);
  triggerLedPulse(LED_REACTION_PEAK, 1, now);
  registerCareCredit(CARE_PET_BIT, "PET", now);

  if ((reaction == R_NONE && userReactionCanStart(now)) || reaction == R_PET) {
    // Repeated valid petting refreshes the affectionate pose immediately.
    startPetReaction(now);
  } else {
    pendingPetVisual = true;
  }
}

void handleFoodEvent(uint8_t foodNumber, uint32_t now) {
  // A physical SLEEP tag owns the interaction state until it is removed.
  if (reaction == R_SLEEP || pendingSleepVisual) {
    tandoLog.println("FOOD IGNORED - SLEEP ACTIVE");
    return;
  }

  // Real FOOD feedback owns the screen immediately. If PET Request was
  // visible, hide it now and retry after the FOOD reaction if still needed.
  if (petRequestPromptActive) {
    interruptTrackedPetRequestForRetry(now);
  }
  satisfyHungerNeedForStage(now);
  interruptAutonomousForInteraction(now);
  notifyUserInteraction(now);
  triggerLedPulse(LED_REACTION_PEAK, 1, now);

  if (foodNumber == 1) {
    tandoLog.println("FOOD TAG 1 ACCEPTED");
  } else {
    tandoLog.println("FOOD TAG 2 ACCEPTED");
  }

  registerCareCredit(CARE_FOOD_BIT, "FOOD", now);

  if (!reactionIsBusy() && userReactionCanStart(now)) {
    startFoodReaction(now);
  } else {
    // Both food tags use the same visual, but keep the latest tag number for logs.
    pendingFoodVisual = foodNumber;
  }
}

static void requestSleepVisual(uint32_t now) {
  if (hungerPromptActive) interruptTrackedHungerPromptForRetry(now);
  if (petRequestPromptActive) interruptTrackedPetRequestForRetry(now);
  interruptAutonomousForInteraction(now);
  triggerLedPulse(LED_REACTION_PEAK, 1, now);

  // Both sources hold the same animation, including during a pending
  // system event. Reconnecting while waking cancels the wake timer.
  sleepWakeStart = 0;
  pendingPetVisual = false;
  pendingFoodVisual = 0;
  pendingConfusedVisual = false;

  if (reactionIsSystemPriority()) {
    pendingSleepVisual = true;
    return;
  }

  pendingSleepVisual = false;

  if (reaction != R_SLEEP) {
    if (reactionIsBusy()) {
      // SLEEP still preempts ordinary user reactions, but allow a short
      // neutral visual handoff so the previous expression does not leak in.
      reaction = R_NONE;
      foodBlinkTriggered = false;
      beginReactionSettle(now);
    }

    if (userReactionCanStart(now)) {
      startSleepReaction(now);
    } else {
      pendingSleepVisual = true;
    }
  }
}

static void acceptSleepInput(uint32_t now) {
  notifyUserInteraction(now);
  grantSleepCreditForInput(now);
  requestSleepVisual(now);
}

void handleSleepEvent(uint32_t now) {
  bool alreadyHeld = sleepHeld();
  sleepTagPresent = true;
  if (!alreadyHeld) acceptSleepInput(now);
}

static uint32_t chargerMv;
uint32_t chargerMilliVolts() { return chargerMv; }

static void setChargerConnected(bool connected, uint32_t now) {
  if (connected == externalPower) return;
  externalPower = connected;
  tandoLog.printf("CHARGER %s mv=%lu\n", connected ? "CONNECTED" : "REMOVED",
                  (unsigned long)chargerMv);
  if (!connected) releaseSleepIfIdle(now);
  else if (!sleepTagPresent) acceptSleepInput(now);
}

static bool chargerSample;
static uint32_t chargerSampleSince;
static uint32_t lastChargerPoll;

void setupChargerSense() {
  // Arduino-ESP32 requires an initialized channel for per-pin attenuation.
  analogRead(CHARGER_SENSE_PIN);
  analogSetPinAttenuation(CHARGER_SENSE_PIN, ADC_11db);
#ifdef ARDUINO_ARCH_ESP32
  // Probe only at boot, before debounce. A low-impedance divider barely
  // moves with weak pulls. An open lead follows them. Never drive the pin.
  const gpio_num_t pin = (gpio_num_t)CHARGER_SENSE_PIN;
  const bool upOk = rtc_gpio_pulldown_dis(pin) == ESP_OK &&
                    rtc_gpio_pullup_en(pin) == ESP_OK;
  delayMicroseconds(500);
  const unsigned upRaw = analogRead(CHARGER_SENSE_PIN);
  const long upMv = analogReadMilliVolts(CHARGER_SENSE_PIN);
  const bool upOff = rtc_gpio_pullup_dis(pin) == ESP_OK;
  const bool downOk = rtc_gpio_pulldown_en(pin) == ESP_OK;
  delayMicroseconds(500);
  const unsigned downRaw = analogRead(CHARGER_SENSE_PIN);
  const long downMv = analogReadMilliVolts(CHARGER_SENSE_PIN);
  tandoLog.printf("CHARGER PROBE ok=%d upRaw=%u upMv=%ld downRaw=%u downMv=%ld\n",
                  upOk && upOff && downOk, upRaw, upMv, downRaw, downMv);
#endif
  chargerMv = analogReadMilliVolts(CHARGER_SENSE_PIN);
  chargerSample = chargerMv >= CHARGER_ON_MV;
  chargerSampleSince = lastChargerPoll = millis();
}

void updateChargerSense(uint32_t now) {
  if (now - lastChargerPoll < CHARGER_POLL_MS) return;
  lastChargerPoll = now;
  chargerMv = analogReadMilliVolts(CHARGER_SENSE_PIN);
  // A sample between thresholds cancels an unconfirmed transition.
  bool high = externalPower ? chargerMv > CHARGER_OFF_MV : chargerMv >= CHARGER_ON_MV;
  if (high != chargerSample) {
    chargerSample = high;
    chargerSampleSince = now;
  } else if (high != externalPower &&
             now - chargerSampleSince >= (high ? CHARGER_STABLE_MS : CHARGER_RESUME_MS)) {
    if (!high) tandoLog.printf("CHARGER LOW stableMs=%lu\n", (unsigned long)(now - chargerSampleSince));
    setChargerConnected(high, now);
  }
  if (externalPower && reaction == R_SLEEP) lastInteractionMs = now;
}

void handleUnknownRfidEvent(uint32_t now) {
  if (reaction == R_SLEEP || pendingSleepVisual) return;

  if (hungerPromptActive) interruptTrackedHungerPromptForRetry(now);
  if (petRequestPromptActive) interruptTrackedPetRequestForRetry(now);
  interruptAutonomousForInteraction(now);
  notifyUserInteraction(now);
  triggerLedPulse(LED_REACTION_PEAK, 1, now);

  if (!reactionIsBusy() && userReactionCanStart(now)) {
    startConfusedReaction(now);
  } else {
    pendingConfusedVisual = true;
  }
}

void servicePendingSystemReaction(uint32_t now) {
  // Persistent Sleep is an absolute visual lock. Stage Unlock/Completion stay
  // queued and are shown only after the SLEEP tag is removed and wake finishes.
  if (reaction == R_SLEEP) return;

  if (reactionIsBusy()) return;

  if (pendingCompletion) {
    pendingCompletion = false;
    pendingUnlockMask = 0;
    startCompletionReaction(now);
    return;
  }

  // Preserve both unlock events if a long SLEEP state spans multiple time gates.
  if (pendingUnlockMask & PENDING_UNLOCK_STAGE2) {
    pendingUnlockMask &= ~PENDING_UNLOCK_STAGE2;
    startUnlockReaction(2, now);
    return;
  }

  if (pendingUnlockMask & PENDING_UNLOCK_STAGE3) {
    pendingUnlockMask &= ~PENDING_UNLOCK_STAGE3;
    startUnlockReaction(3, now);
  }
}

void servicePendingUserReaction(uint32_t now) {
  if (reactionIsBusy()) return;
  if (!userReactionCanStart(now)) return;

  // A request cancelled before the handoff must not put Tando to sleep.
  if (pendingSleepVisual) {
    pendingSleepVisual = false;
    if (sleepHeld()) {
      startSleepReaction(now);
      return;
    }
  }

  // RFID feedback is explicit, then PET, then friendly unknown-card feedback.
  if (pendingFoodVisual != 0) {
    pendingFoodVisual = 0;
    startFoodReaction(now);
    return;
  }

  if (pendingPetVisual) {
    pendingPetVisual = false;
    startPetReaction(now);
    return;
  }

  if (pendingConfusedVisual) {
    pendingConfusedVisual = false;
    startConfusedReaction(now);
  }
}

void finishReaction(uint32_t now) {
  if (reaction == R_SLEEP) {
    sleepWakeStart = 0;
  }

  reaction = R_NONE;
  foodBlinkTriggered = false;

  // Prevent expired visual timers from firing immediately after Wake or
  // another long reaction. Both blink and autonomous personality get a fresh,
  // unpredictable delay after every user/system reaction.
  beginReactionSettle(now);
  scheduleNextAutonomous(now);
}

void updateReaction(uint32_t now) {
  if (reaction == R_NONE) {
      return;
  }

  uint32_t elapsed = now - reactionStart;

  switch (reaction) {
    case R_PET:
      // Long enough to be unmistakable, but still quick enough for repeated play.
      if (elapsed >= 4800) finishReaction(now);
      break;

    case R_FOOD:
      if (!foodBlinkTriggered && elapsed >= 450) {
        startBlink(now);
        foodBlinkTriggered = true;
      }
      if (elapsed >= 3350) finishReaction(now);
      break;

    case R_SLEEP:
      if (!sleepHeld()) {
        if (sleepWakeStart == 0) {
          sleepWakeStart = now;
        }

        if ((now - sleepWakeStart) >= SLEEP_WAKE_MS) {
          finishReaction(now);
          chooseIdleLook(now);
        }
      }
      break;

    case R_CONFUSED:
      if (elapsed >= 1400) finishReaction(now);
      break;

    case R_UNLOCK2:
      if (elapsed >= 1800) finishReaction(now);
      break;

    case R_UNLOCK3:
      if (elapsed >= 2200) finishReaction(now);
      break;

    case R_COMPLETE:
      if (elapsed >= 4300) finishReaction(now);
      break;

    default:
      finishReaction(now);
      break;
  }
}
