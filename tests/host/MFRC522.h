#pragma once
#include "Arduino.h"

struct MFRC522 {
  enum StatusCode { STATUS_OK, STATUS_ERROR, STATUS_COLLISION, STATUS_TIMEOUT };
  struct Uid { byte size, uidByte[10]; } uid;
  const byte *card;
  constexpr MFRC522(int, int) : uid{}, card(nullptr) {}
  static constexpr byte UNUSED_PIN = 255;
  enum Register { ErrorReg, VersionReg, TxControlReg, CommandReg, ComIrqReg, TxASKReg, TModeReg,
                  TxModeReg, RxModeReg, TPrescalerReg, TReloadRegH, TReloadRegL };
  byte rxMode = 0, reloadHigh = 3, reloadLow = 0xe8;
  unsigned wakeTicks = 12;  // First reply, in 25 us ticks.
  bool malformed = false;
  byte version = 0x92, irq = 1;
  bool selectError = false;
  unsigned initialized = 0;
  void PCD_Init() {
    ++initialized;
    antenna = true;
    poweredDown = false;
    irq = 1;
    rxMode = 0;
    reloadHigh = 3;
    reloadLow = 0xe8;
    selectError = false;
  }
  void PCD_WriteRegister(Register reg, byte value) {
    if (reg == TReloadRegH) reloadHigh = value;
    if (reg == TReloadRegL) reloadLow = value;
  }
  byte PCD_ReadRegister(Register reg) {
    switch (reg) {
      case ErrorReg: return 0;
      case VersionReg: return version;
      case TxControlReg: return antenna ? 3 : 0;
      case CommandReg: return poweredDown ? 0x10 : 0;
      case ComIrqReg: return irq;
      case TxASKReg: return 0x40;
      case TModeReg: return 0x80;
      case TxModeReg: return 0;
      case RxModeReg: return rxMode;
      case TPrescalerReg: return 0xa9;
      case TReloadRegH: return reloadHigh;
      case TReloadRegL: return reloadLow;
    }
    return 0;
  }
  bool poweredDown = false, antenna = true;
  void PCD_AntennaOff() { antenna = false; }
  void PCD_AntennaOn() { antenna = true; }
  void PCD_SoftPowerDown() { poweredDown = true; }
  void PCD_SoftPowerUp() { poweredDown = false; }
  StatusCode PICC_WakeupA(byte *, byte *) {
    if (wakeTicks > (unsigned(reloadHigh) << 8 | reloadLow)) return STATUS_TIMEOUT;
    if (malformed) return STATUS_ERROR;
    return card && antenna && !poweredDown && !rxMode ? STATUS_OK : STATUS_TIMEOUT;
  }
  StatusCode PICC_Select(Uid *out) {
    if (!card || selectError || reloadHigh != 3 || reloadLow != 0xe8) return STATUS_ERROR;
    out->size = 4;
    memcpy(out->uidByte, card, 4);
    return STATUS_OK;
  }
  void PICC_HaltA() {}
  void PCD_StopCrypto1() {}
};
