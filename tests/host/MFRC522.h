#pragma once
#include "Arduino.h"

struct MFRC522 {
  enum StatusCode { STATUS_OK, STATUS_COLLISION, STATUS_TIMEOUT };
  struct Uid { byte size, uidByte[10]; } uid;
  const byte *card;
  constexpr MFRC522(int, int) : uid{}, card(nullptr) {}
  static constexpr byte UNUSED_PIN = 255;
  enum Register { VersionReg, TxControlReg, CommandReg, ComIrqReg, TxASKReg, TModeReg };
  byte version = 0x92, irq = 1;
  bool selectError = false;
  unsigned initialized = 0;
  void PCD_Init() {
    ++initialized;
    antenna = true;
    poweredDown = false;
    irq = 1;
    selectError = false;
  }
  byte PCD_ReadRegister(Register reg) {
    switch (reg) {
      case VersionReg: return version;
      case TxControlReg: return antenna ? 3 : 0;
      case CommandReg: return poweredDown ? 0x10 : 0;
      case ComIrqReg: return irq;
      case TxASKReg: return 0x40;
      case TModeReg: return 0x80;
    }
    return 0;
  }
  bool poweredDown = false, antenna = true;
  void PCD_AntennaOff() { antenna = false; }
  void PCD_AntennaOn() { antenna = true; }
  void PCD_SoftPowerDown() { poweredDown = true; }
  void PCD_SoftPowerUp() { poweredDown = false; }
  StatusCode PICC_WakeupA(byte *, byte *) { return card && antenna && !poweredDown ? STATUS_OK : STATUS_TIMEOUT; }
  bool PICC_ReadCardSerial() {
    if (!card || selectError) return false;
    uid.size = 4;
    memcpy(uid.uidByte, card, 4);
    return true;
  }
  void PICC_HaltA() {}
  void PCD_StopCrypto1() {}
};
