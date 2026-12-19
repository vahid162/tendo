#include "Rfid.h"
#include "Diagnostics.h"
#include "TandoConfig.h"
#include "Demo.h"
#include "Reactions.h"
#include <SPI.h>
#include <MFRC522.h>

// Owns the RC522 reader and its card-present/removal latch.

// Local declarations replace Arduino-generated prototypes.
static bool uidMatches(const byte *target, byte targetSize);
static void printUid();

static MFRC522 rfid(RFID_SS, RFID_RST);
static MFRC522::Uid latchedUid = {};
// Keep one replacement event while the wake animation owns the eyes.
enum class Tag { None, Food1, Food2, Sleep, Unknown };
static Tag afterWake = Tag::None;
static bool rfidLatchedIsSleep = false;
static uint32_t rfidNoCardSince = 0;

bool uidMatches(const byte *target, byte targetSize) {
  if (rfid.uid.size != targetSize) return false;

  for (byte i = 0; i < targetSize; i++) {
    if (rfid.uid.uidByte[i] != target[i]) return false;
  }

  return true;
}

void printUid() {
  Serial.print("RFID UID:");
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) Serial.print(" 0");
    else Serial.print(" ");
    Serial.print(rfid.uid.uidByte[i], HEX);
  }
  Serial.println();
}

static void releaseCard(uint32_t now) {
  if (rfidLatchedIsSleep) releaseSleepTag(now);
  latchedUid.size = 0;
  rfidLatchedIsSleep = false;
  rfidNoCardSince = 0;
  tandoLog.println("RFID READY");
}

static void dispatchTag(Tag tag, uint32_t now) {
  switch (tag) {
    case Tag::Food1: handleFoodEvent(1, now); break;
    case Tag::Food2: handleFoodEvent(2, now); break;
    case Tag::Sleep:
      tandoLog.println("SLEEP TAG ACCEPTED");
      handleSleepEvent(now);
      break;
    case Tag::Unknown:
      tandoLog.println("UNKNOWN RFID TAG");
      handleUnknownRfidEvent(now);
      break;
    case Tag::None: break;
  }
}

void updateRFID(uint32_t now) {
  if (afterWake != Tag::None && reaction != R_SLEEP && !pendingSleepVisual) {
    dispatchTag(afterWake, now);
    afterWake = Tag::None;
  }

  // WUPA also sees a previously halted card. A response alone does not
  // establish its identity. Select it before deciding whether it changed.
  byte atqa[2];
  byte size = sizeof(atqa);
  MFRC522::StatusCode status = rfid.PICC_WakeupA(atqa, &size);
  if ((status != MFRC522::STATUS_OK && status != MFRC522::STATUS_COLLISION) ||
      !rfid.PICC_ReadCardSerial()) {
    if (latchedUid.size == 0) return;
    if (rfidNoCardSince == 0) rfidNoCardSince = now;
    else if (now - rfidNoCardSince >= RFID_REARM_MS) releaseCard(now);
    return;
  }
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  rfidNoCardSince = 0;

  if (latchedUid.size && uidMatches(latchedUid.uidByte, latchedUid.size)) {
    if (rfidLatchedIsSleep && reaction == R_SLEEP) lastInteractionMs = now;
    return;
  }
  if (latchedUid.size) releaseCard(now);
  latchedUid = rfid.uid;
  printUid();
  logLiveCard(rfid.uid.uidByte, rfid.uid.size);

  Tag tag = Tag::Unknown;
  if (uidMatches(FOOD1_UID, FOOD1_UID_SIZE)) tag = Tag::Food1;
  else if (uidMatches(FOOD2_UID, FOOD2_UID_SIZE)) tag = Tag::Food2;
  else if (uidMatches(SLEEP_UID, SLEEP_UID_SIZE)) tag = Tag::Sleep;

  rfidLatchedIsSleep = tag == Tag::Sleep;
  if (reaction == R_SLEEP && !sleepHeld() && !rfidLatchedIsSleep) {
    afterWake = tag;
    tandoLog.println("RFID REPLACEMENT QUEUED UNTIL WAKE");
    return;
  }
  afterWake = Tag::None;
  dispatchTag(tag, now);
}

void suspendRfid() {
  rfid.PCD_AntennaOff();
  rfid.PCD_SoftPowerDown();
  rfidNoCardSince = 0;
}

void resumeRfid() {
  rfid.PCD_SoftPowerUp();
  rfid.PCD_AntennaOn();
}

void setupRfid() {
  // ----------------------------------------------------------
  // RC522
  // ----------------------------------------------------------
  SPI.begin(RFID_SCK, RFID_MISO, RFID_MOSI, RFID_SS);
  rfid.PCD_Init();
  delay(20);
  tandoLog.println("RC522 READY");
}
