#pragma once
#include "Arduino.h"

// Track geometry without allocating a display. The eye renderer draws
// the glow first, the face second and a small reflection last.
struct GFXcanvas16 {
  unsigned circles = 0, masks = 0, rounded = 0;
  uint16_t pixel = 0;
  int eyeX = 0, eyeW = 0, eyeH = 0, glowBottom = 0;
  int iconTop = 240, iconBottom = -1;
  constexpr GFXcanvas16(int, int) {}
  void includeY(int y) {
    if (y < iconTop) iconTop = y;
    if (y > iconBottom) iconBottom = y;
  }
  void fillCircle(int, int y, int r, uint16_t) {
    ++circles;
    includeY(y - r);
    includeY(y + r);
  }
  void fillRect(int, int, int, int, uint16_t) { ++masks; }
  void fillRoundRect(int x, int y, int w, int h, int, uint16_t) {
    if (rounded == 0) glowBottom = y + h - 1;
    if (rounded == 1) { eyeX = x; eyeW = w; eyeH = h; }
    ++rounded;
  }
  void fillTriangle(int, int y1, int, int y2, int, int y3, uint16_t) {
    includeY(y1); includeY(y2); includeY(y3);
  }
  void fillScreen(uint16_t) {}
  void drawPixel(int, int, uint16_t) {}
  void drawLine(int, int y1, int, int y2, uint16_t) {
    includeY(y1); includeY(y2);
  }
  uint16_t *getBuffer() { return &pixel; }
};
