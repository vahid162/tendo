#pragma once
#include "Arduino.h"

struct MFRC522 {
  enum StatusCode { STATUS_OK, STATUS_COLLISION, STATUS_TIMEOUT };
  struct Uid { byte size, uidByte[10]; } uid;
  const byte *card;
  constexpr MFRC522(int, int) : uid{}, card(nullptr) {}
  void PCD_Init() {}
  StatusCode PICC_WakeupA(byte *, byte *) { return card ? STATUS_OK : STATUS_TIMEOUT; }
  bool PICC_ReadCardSerial() {
    if (!card) return false;
    uid.size = 4;
    memcpy(uid.uidByte, card, 4);
    return true;
  }
  void PICC_HaltA() {}
  void PCD_StopCrypto1() {}
};
