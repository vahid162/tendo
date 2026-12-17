#pragma once
#include "Arduino.h"

// Trace circular accents drawn by drawFantasyEye, without allocating a panel.
struct GFXcanvas16 {
  unsigned circles;
  uint16_t pixel;
  constexpr GFXcanvas16(int, int) : circles(0), pixel(0) {}
  void fillCircle(int, int, int, uint16_t) { ++circles; }
  void fillRect(int, int, int, int, uint16_t) {}
  void fillRoundRect(int, int, int, int, int, uint16_t) {}
  void fillTriangle(int, int, int, int, int, int, uint16_t) {}
  void fillScreen(uint16_t) {}
  void drawPixel(int, int, uint16_t) {}
  void drawLine(int, int, int, int, uint16_t) {}
  uint16_t *getBuffer() { return &pixel; }
};
