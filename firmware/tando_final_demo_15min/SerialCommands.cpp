#include "SerialCommands.h"
#include "Diagnostics.h"
#include "TandoConfig.h"
#include "Demo.h"
#include "Reactions.h"
#include "CareRequests.h"
#include "Eyes.h"
#include "Touch.h"
#include "Rfid.h"
#include "Wireless.h"

// Serial diagnostics and previews call the same subsystem APIs as real inputs.

void printDemoStatus(uint32_t now) {
  uint32_t elapsed = getActiveElapsedMs(now);
  uint32_t stageElapsed = getStageActiveElapsedMs(now);

  tandoLog.println();
  tandoLog.println("---------- TANDO STATUS ----------");
  tandoLog.printf("POWER cpu=%luMHz frameMs=%lu\n", (unsigned long)getCpuFrequencyMhz(),
                  (unsigned long)frameIntervalMs());
  tandoLog.printf("Charger GPIO%u mv=%lu raw=%u connected=%d sleepTag=%d sleepHeld=%d\n",
                  unsigned(CHARGER_SENSE_PIN), (unsigned long)chargerMilliVolts(),
                  unsigned(analogRead(CHARGER_SENSE_PIN)), chargerConnected(), sleepTagPresent, sleepHeld());
  printRfidStatus();
  tandoLog.print("Demo started: ");
  tandoLog.println(demoStarted ? "YES" : "NO");
  tandoLog.print("Clock running: ");
  tandoLog.println(demoClockRunning ? "YES" : "NO / PAUSED");
  tandoLog.print("Active time: ");
  tandoLog.print(elapsed / 60000UL);
  tandoLog.print("m ");
  tandoLog.print((elapsed / 1000UL) % 60UL);
  tandoLog.println("s");
  tandoLog.print("Stage: ");
  tandoLog.println(currentStage);
  tandoLog.print("Stage-local active time: ");
  tandoLog.print(stageElapsed / 60000UL);
  tandoLog.print("m ");
  tandoLog.print((stageElapsed / 1000UL) % 60UL);
  tandoLog.println("s");
  tandoLog.print("Sleep credit window: ");
  tandoLog.println(sleepCreditWindowOpen(now) ? "OPEN" : "CLOSED");
  tandoLog.print("Sleep credited this Stage: ");
  tandoLog.println(sleepCreditedThisStage() ? "YES" : "NO");
  tandoLog.print("Sleep Request pending: ");
  tandoLog.println(sleepRequestPending ? "YES" : "NO");
  tandoLog.print("Current-stage care mask: 0x");
  tandoLog.println(stageCareMask, HEX);
  tandoLog.print("Progress credits: ");
  tandoLog.print(visualCredits);
  tandoLog.println(" / 9");
  tandoLog.print("Complete: ");
  tandoLog.println(completionFlag ? "YES" : "NO");
  tandoLog.print("Autonomous state: ");
  tandoLog.println(autonomousStateName(autonomousState));
  tandoLog.print("Hunger requests: stage=");
  tandoLog.print(hungerRequestStage);
  tandoLog.print(" completed=");
  tandoLog.print(hungerRequestsShown);
  tandoLog.print("/");
  tandoLog.print(HUNGER_REQUESTS_PER_STAGE);
  tandoLog.print(" active=");
  tandoLog.print(hungerPromptActive ? "YES" : "NO");
  tandoLog.print(" foodSatisfied=");
  tandoLog.print(hungerNeedSatisfiedThisStage() ? "YES" : "NO");
  tandoLog.print(" nextSlot=");
  tandoLog.print((hungerRequestSlot < HUNGER_REQUESTS_PER_STAGE)
    ? (hungerRequestSlot + 1)
    : HUNGER_REQUESTS_PER_STAGE);
  tandoLog.print("/10 scheduler=");
  if (completionFlag ||
      hungerNeedSatisfiedThisStage() ||
      hungerRequestSlot >= HUNGER_REQUESTS_PER_STAGE) {
    tandoLog.println("STOPPED");
  } else {
    tandoLog.print("RUNNING");
    if (nextHungerRequestAt != 0) {
      uint32_t careWall = getCurrentCareStageWallMs(now);
      uint32_t nextIn = (nextHungerRequestAt > careWall)
        ? (nextHungerRequestAt - careWall)
        : 0;
      tandoLog.print(" nextIn=");
      tandoLog.print(nextIn / 1000UL);
      tandoLog.print("s");
    }
    tandoLog.println();
  }

  tandoLog.print("PET requests: stage=");
  tandoLog.print(petRequestStage);
  tandoLog.print(" completed=");
  tandoLog.print(petRequestsShown);
  tandoLog.print("/");
  tandoLog.print(PET_REQUESTS_PER_STAGE);
  tandoLog.print(" active=");
  tandoLog.print(petRequestPromptActive ? "YES" : "NO");
  tandoLog.print(" petSatisfied=");
  tandoLog.print(petRequestNeedSatisfiedThisStage() ? "YES" : "NO");
  tandoLog.print(" nextSlot=");
  tandoLog.print((petRequestSlot < PET_REQUESTS_PER_STAGE)
    ? (petRequestSlot + 1)
    : PET_REQUESTS_PER_STAGE);
  tandoLog.print("/10 scheduler=");
  if (completionFlag ||
      petRequestNeedSatisfiedThisStage() ||
      petRequestSlot >= PET_REQUESTS_PER_STAGE) {
    tandoLog.println("STOPPED");
  } else {
    tandoLog.print("RUNNING");
    if (nextPetRequestAt != 0) {
      uint32_t careWall = getCurrentCareStageWallMs(now);
      uint32_t nextIn = (nextPetRequestAt > careWall)
        ? (nextPetRequestAt - careWall)
        : 0;
      tandoLog.print(" nextIn=");
      tandoLog.print(nextIn / 1000UL);
      tandoLog.print("s");
    }
    tandoLog.println();
  }
  tandoLog.println("----------------------------------");
}

void printSerialHelp() {
  tandoLog.println();
  tandoLog.println("===== TANDO SERIAL TEST COMMANDS =====");
  tandoLog.println("p = simulate PET");
  tandoLog.println("1 = simulate FOOD TAG 1");
  tandoLog.println("2 = simulate FOOD TAG 2");
  tandoLog.println("s = toggle simulated SLEEP TAG present / removed");
  tandoLog.println("u = simulate UNKNOWN RFID reaction");
  tandoLog.println("l = autonomous LOOK (no progress / no LED pulse)");
  tandoLog.println("w = autonomous WINK (no progress / no LED pulse)");
  tandoLog.println("e = autonomous EYE SMILE (no progress / no LED pulse)");
  tandoLog.println("g = autonomous PLAY INVITE (no progress / no LED pulse)");
  tandoLog.println("h = preview 10 s DRUMSTICK HUNGER overlay on both displays (no Stage count)");
  tandoLog.println("r = preview 10 s PET REQUEST ((HEART)) alert (no Stage count)");
  tandoLog.println("b = blink");
  tandoLog.println("i = print demo status (including Stage-local SLEEP credit/request state)");
  tandoLog.println("t = TTP223 input, debounced level, hold and sleep status");
  tandoLog.println("n = network / OTA status, @ = USB setup (use the pairing script)");
  tandoLog.println("D = RESET ALL DEMO PROGRESS / TIMER NVS");
  tandoLog.println("? = help");
  tandoLog.println("======================================");
  tandoLog.println();
}

void runDemoCommand(char c, uint32_t now) {
  switch (c) {
    case 'p':
      handlePetEvent(now);
      break;

    case '1':
      handleFoodEvent(1, now);
      break;

    case '2':
      handleFoodEvent(2, now);
      break;

    case 's':
      if (sleepTagPresent) {
        releaseSleepTag(now);
      } else if (!reactionIsBusy()) {
        handleSleepEvent(now);
      }
      break;

    case 'u':
      handleUnknownRfidEvent(now);
      break;

    case 'l':
      if (!reactionIsBusy()) {
        cancelAutonomous();
        startAutonomous(AUTO_LOOK, now);
      }
      break;

    case 'w':
      if (!reactionIsBusy()) {
        cancelAutonomous();
        startAutonomous(AUTO_WINK, now);
      }
      break;

    case 'e':
      if (!reactionIsBusy()) {
        cancelAutonomous();
        startAutonomous(AUTO_SMILE, now);
      }
      break;

    case 'g':
      if (!reactionIsBusy()) {
        cancelAutonomous();
        startAutonomous(AUTO_PLAY, now);
      }
      break;

    case 'h':
      if (!hungerOverlayBlockedByPriority() && !petRequestPromptActive) {
        clearHungerPromptRuntime();
        hungerRetryPending = false;
        startHungerPrompt(now, false);
      } else {
        tandoLog.println("HUNGER PREVIEW BLOCKED - CARE/SLEEP/SYSTEM VISUAL ACTIVE");
      }
      break;

    case 'r':
      if (!petRequestBlockedByPriority() && !hungerPromptActive) {
        clearPetRequestPromptRuntime();
        petRequestRetryPending = false;
        startPetRequestPrompt(now, false);
      } else {
        tandoLog.println("PET REQUEST PREVIEW BLOCKED - CARE/REACTION VISUAL ACTIVE");
      }
      break;

    case 'b':
      if (reaction == R_NONE && !sleepRequestPending) {
        startBlink(now);
      } else {
        tandoLog.println("BLINK PREVIEW BLOCKED - REACTION/SLEEP REQUEST VISUAL ACTIVE");
      }
      break;

    case 'i':
      printDemoStatus(now);
      break;

    case 't':
      printTouchDiagnostics(now);
      break;

    case 'D':
      resetDemoState(now);
      cancelAutonomous();
      clearHungerPromptRuntime();
      clearPetRequestPromptRuntime();
      chooseIdleLook(now);
      scheduleNextAutonomous(now);
      syncHungerRequestStage(now);
      syncPetRequestStage(now);
      triggerRingPulse(now);
      break;

    case '?':
      printSerialHelp();
      break;
  }
}

void updateSerial(uint32_t now) {
  while (Serial.available()) {
    char c = Serial.read();
    if (consumeWirelessCommand(c)) continue;

    runDemoCommand(c, now);
  }
}
