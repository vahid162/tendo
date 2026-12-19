#pragma once
#include <Arduino.h>

#ifdef ARDUINO_ARCH_ESP32
extern Print &tandoLog;
#else
// The host regression suite already supplies a fake serial sink.
inline auto &tandoLog = Serial;
inline void logLiveCard(const uint8_t *, size_t) {}
#endif

void configureLogServer(const char *verifier);
void startLogServer();
void stopLogServer();
void pollLogServer(const char *version);
void logLiveCard(const uint8_t *uid, size_t count);
