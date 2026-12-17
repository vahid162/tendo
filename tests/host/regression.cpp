// Host-only tests. Use the actual state machines with fake devices and time.
#include "Touch.cpp"
#include "Demo.cpp"
#include "CareRequests.cpp"
#include "Reactions.cpp"
#include "Rfid.cpp"

BlinkState blinkState;
float blinkAmount;
uint32_t blinkStart, nextBlink;
void triggerRingPulse(uint32_t) {}
void chooseIdleLook(uint32_t) {}
void cancelAutonomous() {}
void interruptAutonomousForInteraction(uint32_t) {}
void scheduleNextBlink(uint32_t) {}
void scheduleNextAutonomous(uint32_t) {}
void startBlink(uint32_t) {}
float smoothStep(float t) { return t; }

static void edge(uint32_t time, bool high) {
  tick = time;
  level = high;
  edgeHandler();
}
static void poll(uint32_t time) {
  tick = time;
  updateTouch(time);
}
#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (0)

int main() {
  setupDemoStorage();
  setupTouch();
  CHECK(edgeHandler && PET_MIN_MS == 1000);
  edge(100, true);
  poll(165);
  edge(1099, false);
  poll(1120);
  poll(1150);
  CHECK(reaction == R_NONE);

  // The actual falling edge is between polls.
  edge(1200, true);
  poll(1260);
  poll(2199);
  CHECK(reaction == R_NONE);
  edge(2200, false);
  poll(2220);
  CHECK(reaction == R_PET && visualCredits == 1);
  poll(2250);
  edge(2260, true);
  poll(2310);
  poll(3260);
  CHECK(reactionStart == 3260 && visualCredits == 1);
  poll(5000);
  CHECK(reactionStart == 3260);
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
  poll(743);
  CHECK(!pendingPetVisual);
  poll(744);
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
  return 0;
}
