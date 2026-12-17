#pragma once
struct FakeSPI { void begin(int, int, int, int) {} } SPI;
constexpr int HSPI = 1;
struct SPIClass {
  constexpr explicit SPIClass(int) {}
  bool begin(int, int, int, int) { return true; }
};
