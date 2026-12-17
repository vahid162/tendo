#pragma once
#include "SPI.h"

struct Adafruit_GC9A01A {
  constexpr Adafruit_GC9A01A(SPIClass *, int, int, int) {}
  void begin(unsigned) {}
  void setRotation(int) {}
  void setSPISpeed(unsigned) {}
  void fillScreen(uint16_t) {}
  void startWrite() {}
  void setAddrWindow(int, int, int, int) {}
  void writePixels(uint16_t *, unsigned) {}
  void endWrite() {}
};
