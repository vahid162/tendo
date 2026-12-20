#pragma once
#include <stdint.h>
#include <string.h>

using byte = uint8_t;
constexpr float PI = 3.141592653589793f, TWO_PI = 2 * PI;
constexpr int OUTPUT = 1;
inline void digitalWrite(int, int) {}
constexpr int HIGH = 1, LOW = 0, CHANGE = 3, HEX = 16, INPUT_PULLDOWN = 5;
struct Log {
  template<typename ...A> void print(A...) {}
  template<typename ...A> void println(A...) {}
  template<typename ...A> void printf(A...) {}
} Serial;

static uint32_t tick;
static uint32_t cpuMHz = 240;
static unsigned clockChanges;
inline uint32_t getCpuFrequencyMhz() { return cpuMHz; }
inline bool setCpuFrequencyMhz(uint32_t mhz) {
  ++clockChanges;
  cpuMHz = mhz;
  return true;
}
static bool level;
static uint32_t powerMv;
constexpr int ADC_11db = 3;
inline void analogSetPinAttenuation(int, int) {}
inline int analogRead(int) { return 0; }
inline uint32_t analogReadMilliVolts(int pin) { return pin == 9 ? powerMv : 0; }
static void (*edgeHandler)();
inline uint32_t millis() { return tick; }
inline void delay(unsigned) {}
inline void delayMicroseconds(unsigned) {}
inline void pinMode(int, int) {}
inline int digitalRead(int pin) { return pin == 8 && level; }
inline int digitalPinToInterrupt(int pin) { return pin; }
inline void attachInterrupt(int, void (*handler)(), int) { edgeHandler = handler; }
inline bool ledcAttach(int, int, int) { return true; }
static int ledDuty;
inline void ledcWrite(int, int duty) { ledDuty = duty; }
inline long random(long lo, long) { return lo; }
inline long random(long) { return 0; }

using portMUX_TYPE = int;
#define ARDUINO_ISR_ATTR
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL_ISR(lock) ((void)(lock))
#define portEXIT_CRITICAL_ISR(lock) ((void)(lock))
#define portENTER_CRITICAL(lock) ((void)(lock))
#define portEXIT_CRITICAL(lock) ((void)(lock))
