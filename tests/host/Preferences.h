#pragma once
#include "Arduino.h"

// Model individually committed keys. A zero write budget simulates power loss.
struct Preferences {
  struct Store {
    uint32_t fields[12];
    byte journal[16];
    bool pending;
  } stores[2];
  int active;
  int budget;

  bool begin(const char *name, bool) {
    active = strcmp(name, "tandoTTPv5") == 0;
    budget = -1;
    return true;
  }
  void end() {}
  void clear() { stores[active] = {}; }
  bool writable() {
    if (budget == 0) return false;
    if (budget > 0) --budget;
    return true;
  }
  bool isKey(const char *key) {
    return strcmp(key, "pending5") == 0 && stores[active].pending;
  }
  uint32_t &field(const char *key) {
    const char *names[] = {"ver","elapsed","stage","credits","mask","started",
                           "done","hStage","hCount","pStage","pCount"};
    for (int i = 0; i < 11; ++i)
      if (!strcmp(names[i], key)) return stores[active].fields[i];
    return stores[active].fields[11];
  }
  unsigned getUInt(const char *key, unsigned) { return field(key); }
  byte getUChar(const char *key, byte) { return byte(field(key)); }
  bool getBool(const char *key, bool) { return field(key) != 0; }
  unsigned putUInt(const char *key, unsigned value) {
    if (!writable()) return 0;
    field(key) = value;
    return 4;
  }
  unsigned putUChar(const char *key, byte value) { return putUInt(key, value) != 0; }
  unsigned putBool(const char *key, bool value) { return putUChar(key, value); }
  unsigned putBytes(const char *, const void *value, unsigned len) {
    if (!writable() || len != sizeof(stores[active].journal)) return 0;
    memcpy(stores[active].journal, value, len);
    stores[active].pending = true;
    return len;
  }
  unsigned getBytes(const char *key, void *value, unsigned len) {
    if (!isKey(key) || len != sizeof(stores[active].journal)) return 0;
    memcpy(value, stores[active].journal, len);
    return len;
  }
  bool remove(const char *key) {
    if (!writable() || !isKey(key)) return false;
    stores[active].pending = false;
    return true;
  }
};
