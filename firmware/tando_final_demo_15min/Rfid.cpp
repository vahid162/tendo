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

// Own NRSTPD here: PCD_Init would otherwise leave it as an input on some boots.
static MFRC522 rfid(RFID_SS, MFRC522::UNUSED_PIN);
static MFRC522::Uid latchedUid = {};
// Keep one replacement event while the wake animation owns the eyes.
enum class Tag { None, Food1, Food2, Sleep, Unknown };
static Tag afterWake = Tag::None;
static bool rfidLatchedIsSleep = false;
static uint32_t rfidNoCardSince = 0;
static bool suspended, resetPending;
static byte readerVersion, antennaBits, faultStreak, recentFaultCount;
static uint32_t recentFaults[RFID_BURST_LIMIT];  // Newest first.
static uint32_t polls, reads, faults, recoveries, lastRecovery;
static const char *lastFault = "none";

void printRfidStatus() {
  tandoLog.printf("RC522 ver=%02X antenna=%u suspended=%d resetting=%d latched=%d polls=%lu reads=%lu faults=%lu resets=%lu last=%s\n",
                  unsigned(readerVersion), unsigned(antennaBits), suspended,
                  resetPending, latchedUid.size != 0, (unsigned long)polls,
                  (unsigned long)reads, (unsigned long)faults,
                  (unsigned long)recoveries, lastFault);
}

static bool readerResponding() {
  readerVersion = rfid.PCD_ReadRegister(MFRC522::VersionReg);
  antennaBits = rfid.PCD_ReadRegister(MFRC522::TxControlReg) & 0x03;
  return readerVersion != 0 && readerVersion != 0xff && antennaBits == 3 &&
         !(rfid.PCD_ReadRegister(MFRC522::CommandReg) & 0x10) &&
         (rfid.PCD_ReadRegister(MFRC522::TxASKReg) & 0x40) &&
         // Match the rates and 25 ms timer written by MFRC522::PCD_Init.
         // A working timer alone cannot detect a wrong receive rate.
         !(rfid.PCD_ReadRegister(MFRC522::TxModeReg) & 0xf8) &&
         !(rfid.PCD_ReadRegister(MFRC522::RxModeReg) & 0xfc) &&
         rfid.PCD_ReadRegister(MFRC522::TModeReg) == 0x80 &&
         rfid.PCD_ReadRegister(MFRC522::TPrescalerReg) == 0xa9 &&
         rfid.PCD_ReadRegister(MFRC522::TReloadRegH) == 0x03 &&
         rfid.PCD_ReadRegister(MFRC522::TReloadRegL) == 0xe8;
}

static void initReader() {
  rfid.PCD_Init();
  faultStreak = recentFaultCount = 0;
  resetPending = false;
  tandoLog.println(readerResponding() ? "RC522 READY" : "RC522 CHECK FAILED");
}

static void readerFault(const char *reason, uint32_t now) {
  rfidNoCardSince = 0;  // A failed transaction is not proof of removal.
  ++faults;
  lastFault = reason;
  if (faultStreak < RFID_FAILURE_LIMIT) ++faultStreak;
  // Empty polls break the streak, but a failed SELECT interleaved with
  // empty polls can otherwise keep the previous tag latched forever.
  if (recentFaultCount < RFID_BURST_LIMIT) ++recentFaultCount;
  for (byte i = recentFaultCount - 1; i > 0; --i) recentFaults[i] = recentFaults[i - 1];
  recentFaults[0] = now;
  if (faultStreak < RFID_FAILURE_LIMIT && recentFaultCount < RFID_BURST_LIMIT) return;
  if (recoveries && now - lastRecovery < RFID_RECOVERY_GAP_MS) return;
  ++recoveries;
  lastRecovery = now;
  tandoLog.printf("RC522 RECOVERY cause=%s ver=%02X antenna=%u\n",
                  reason, unsigned(readerVersion), unsigned(antennaBits));
  // Only reset the reader. Let its oscillator settle until the next poll.
  digitalWrite(RFID_RST, LOW);
  delayMicroseconds(5);
  digitalWrite(RFID_RST, HIGH);
  resetPending = true;
}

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
  if (suspended) return;
  if (resetPending) {
    if (now - lastRecovery >= RFID_POLL_MS) initReader();
    return;
  }
  if (afterWake != Tag::None && reaction != R_SLEEP && !pendingSleepVisual) {
    dispatchTag(afterWake, now);
    afterWake = Tag::None;
  }

  ++polls;
  while (recentFaultCount && now - recentFaults[recentFaultCount - 1] > RFID_BURST_MS) {
    --recentFaultCount;
  }
  if (!readerResponding()) {
    readerFault("registers", now);
    return;
  }

  // The library reports STATUS_TIMEOUT for both a healthy empty field
  // (chip TimerIRq) and a host deadline with no response from the reader.
  byte atqa[2];
  byte size = sizeof(atqa);
  MFRC522::StatusCode status = rfid.PICC_WakeupA(atqa, &size);
  if (status == MFRC522::STATUS_TIMEOUT) {
    const byte irq = rfid.PCD_ReadRegister(MFRC522::ComIrqReg);
    if (!(irq & 0x01) || irq == 0xff) {
      readerFault("timer", now);
      return;
    }
    faultStreak = 0;
    if (latchedUid.size == 0) return;
    if (rfidNoCardSince == 0) rfidNoCardSince = now;
    else if (now - rfidNoCardSince >= RFID_REARM_MS) releaseCard(now);
    return;
  }
  if (status != MFRC522::STATUS_OK && status != MFRC522::STATUS_COLLISION) {
    readerFault("wake", now);
    return;
  }
  if (!rfid.PICC_ReadCardSerial()) {
    readerFault("select", now);
    return;
  }
  ++reads;
  faultStreak = recentFaultCount = 0;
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
  suspended = true;
  rfid.PCD_AntennaOff();
  rfid.PCD_SoftPowerDown();
  rfidNoCardSince = 0;
}

void resumeRfid() {
  suspended = false;
  rfid.PCD_SoftPowerUp();
  // Reapply timer, modulation and antenna settings after charger sleep.
  initReader();
}

void setupRfid() {
  // ----------------------------------------------------------
  // RC522
  // ----------------------------------------------------------
  SPI.begin(RFID_SCK, RFID_MISO, RFID_MOSI, RFID_SS);
  pinMode(RFID_RST, OUTPUT);
  digitalWrite(RFID_RST, LOW);
  delayMicroseconds(5);
  digitalWrite(RFID_RST, HIGH);
  delay(50);
  initReader();
}
