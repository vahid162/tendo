#include "Wireless.h"
#include "Diagnostics.h"
#include "Demo.h"
#include "Reactions.h"
#include <esp_wifi.h>
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

namespace {
// USB frame: lowercase hex SSID, passphrase and SHA-256 OTA verifier.
// Only one NVS blob is replaced. Demo progress lives in a separate namespace.
struct Settings {
  char ssid[33];
  char pass[64];
  char verifier[65];
};
constexpr char netSpace[] = "tandoNet";
constexpr char key[] = "sta1";
constexpr char host[] = "tando";
constexpr uint32_t retryMs = 30000;
constexpr uint32_t inputMs = 10000;
char line[64 + 1 + 126 + 1 + 64 + 1];
size_t used;
bool receiving, invalid, configured, online;
uint32_t inputStart, lastAttempt;
const char *firmware;
enum class Change { None, Restart, Pending, Trial };
Change change;
Settings candidate;
uint32_t requestedAt;

bool lowerHex(char c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

bool valid(const Settings &s) {
  if (!s.ssid[0] || s.ssid[32] || s.pass[63] || strlen(s.pass) < 8 || s.verifier[64]) return false;
  for (size_t i = 0; i < 64; ++i) if (!lowerHex(s.verifier[i])) return false;
  return true;
}

bool decode(const char *src, char *out, size_t capacity) {
  size_t len = strlen(src);
  if (!len || (len & 1) || len / 2 >= capacity) return false;
  for (size_t i = 0; i < len; i += 2) {
    if (!lowerHex(src[i]) || !lowerHex(src[i+1])) return false;
    char pair[] = {src[i], src[i+1], 0};
    out[i/2] = (char)strtoul(pair, nullptr, 16);
    if (!out[i/2]) return false;
  }
  out[len/2] = 0;
  return true;
}

bool saveSettings(const Settings &next) {
  if (!valid(next)) return false;
  Preferences p;
  if (!p.begin(netSpace, false)) return false;
  bool saved = p.putBytes(key, &next, sizeof next) == sizeof next;
  p.end();
  return saved;
}

bool storeInput() {
  char *pass = strchr(line, ':');
  if (!pass) return false;
  *pass++ = 0;
  char *hash = strchr(pass, ':');
  if (!hash) return false;
  *hash++ = 0;
  Settings next = {};
  if (strlen(hash) != 64 || !decode(line, next.ssid, sizeof next.ssid) ||
      !decode(pass, next.pass, sizeof next.pass)) return false;
  memcpy(next.verifier, hash, 64);
  return saveSettings(next);
}

void report() {
  if (!configured) tandoLog.println("TANDO NET UNPAIRED");
  else if (!online) tandoLog.println("TANDO NET CONNECTING");
  else tandoLog.printf("TANDO NET ONLINE %s tando.local 3232 v%s slot=%s\n",
      WiFi.localIP().toString().c_str(), firmware, esp_ota_get_running_partition()->label);
}
} // namespace

void reportNetwork() {
  report();
  if (!online) return;
  wifi_ps_type_t ps;
  if (esp_wifi_get_ps(&ps) == ESP_OK) {
    tandoLog.printf("WiFi powerSave=%s\n", ps == WIFI_PS_MIN_MODEM ? "MIN_MODEM" :
                    (ps == WIFI_PS_MAX_MODEM ? "MAX_MODEM" : "NONE"));
  }
}

bool requestRestart() {
  if (receiving || change != Change::None) return false;
  change = Change::Restart;
  requestedAt = millis();
  return true;
}

bool trialActive() { return change == Change::Trial; }

// Keep the paired verifier. Test credentials live in RAM until a second
// authenticated connection on the candidate network confirms reachability.
bool requestNetworkTrial(char *payload) {
  if (receiving || change != Change::None) return false;
  char *pass = strchr(payload, ':');
  if (!pass) return false;
  *pass++ = 0;
  Settings next = {};
  if (!decode(payload, next.ssid, sizeof next.ssid) ||
      !decode(pass, next.pass, sizeof next.pass)) return false;
  Preferences p;
  if (!p.begin(netSpace, true)) return false;
  Settings saved = {};
  bool ok = p.getBytes(key, &saved, sizeof saved) == sizeof saved && valid(saved);
  p.end();
  if (!ok) return false;
  memcpy(next.verifier, saved.verifier, sizeof next.verifier);
  if (!valid(next)) return false;
  candidate = next;
  change = Change::Pending;
  requestedAt = millis();
  return true;
}

bool confirmNetworkTrial() {
  if (!trialActive() || !online || WiFi.SSID() != candidate.ssid || !saveSettings(candidate)) return false;
  memset(&candidate, 0, sizeof candidate);
  change = Change::None;
  return true;
}

bool suspendWireless() {
  if (online) {
    stopLogServer();
    ArduinoOTA.end();
    online = false;
  }
  // An unconfirmed network must not replace the saved one on resume.
  change = Change::None;
  memset(&candidate, 0, sizeof candidate);
  memset(line, 0, sizeof line);
  receiving = invalid = false;
  used = 0;
  return WiFi.mode(WIFI_OFF);
}

void setupWireless(const char *version) {
  firmware = version;
  Preferences p;
  Settings s = {};
  if (p.begin(netSpace, true)) {
    configured = p.getBytesLength(key) == sizeof s &&
                 p.getBytes(key, &s, sizeof s) == sizeof s && valid(s);
    p.end();
  }
  if (!configured) {
    report();
    return;
  }
  // TLS configuration lives across radio restarts.
  static bool logConfigured;
  if (!logConfigured) {
    configureLogServer(s.verifier);
    logConfigured = true;
  }
  ArduinoOTA.setHostname(host);
  ArduinoOTA.setPasswordHash(s.verifier);
  ArduinoOTA.onStart([]() {
    restoreAwakePower();
    if (demoClockRunning) savePersistentState(millis());
    tandoLog.println("TANDO OTA START");
  });
  ArduinoOTA.onEnd([]() { tandoLog.println("TANDO OTA END"); });
  ArduinoOTA.onError([](ota_error_t error) { tandoLog.printf("TANDO OTA ERROR %u\n", unsigned(error)); });
  WiFi.persistent(false);
  WiFi.setHostname(host);
  WiFi.mode(WIFI_STA);
  // Keep the station reachable for multicast discovery, logs and OTA.
  if (!WiFi.setSleep(WIFI_PS_MIN_MODEM)) tandoLog.println("WiFi power save unavailable");
  WiFi.setAutoReconnect(true);
  WiFi.begin(s.ssid, s.pass);
  lastAttempt = millis();
  report();
}

bool consumeWirelessCommand(char c) {
  if (!receiving) {
    if (c == 'n') { report(); return true; }
    if (c != '@') return false;
    if (change != Change::None) { Serial.println("TANDO NET BUSY"); return true; }
    inputStart = millis();
    receiving = true;
    invalid = false;
    used = 0;
    Serial.println("TANDO NET INPUT 1");
    return true;
  }
  // Never interpret provisioning bytes as demo commands.
  if (c == '\n') {
    line[used] = 0;
    bool ok = !invalid && storeInput();
    memset(line, 0, sizeof line);
    receiving = false;
    if (ok) {
      if (demoClockRunning) savePersistentState(millis());
      Serial.println("TANDO NET SAVED");
      Serial.flush();
      ESP.restart();
    } else Serial.println("TANDO NET INVALID");
  } else if (c != '\r') {
    if (used >= sizeof line - 1 || (!lowerHex(c) && c != ':')) invalid = true;
    else line[used++] = c;
  }
  return true;
}

void updateWireless() {
  uint32_t now = millis();
  if (receiving && now - inputStart >= inputMs) {
    receiving = false;
    memset(line, 0, sizeof line);
    tandoLog.println("TANDO NET TIMEOUT");
  }
  if (!configured) return;
  if (change == Change::Restart && now - requestedAt >= 1200) {
    if (demoClockRunning) savePersistentState(now);
    ESP.restart();
    return;
  }
  if (change == Change::Pending && now - requestedAt >= 1200) {
    stopLogServer();
    ArduinoOTA.end();
    online = false;
    change = Change::Trial;
    requestedAt = lastAttempt = now;
    WiFi.disconnect(true, false);
    WiFi.begin(candidate.ssid, candidate.pass);
    return;
  }
  if (trialActive() && now - requestedAt >= 120000) {
    if (demoClockRunning) savePersistentState(now);
    ESP.restart(); // Boot from the unchanged, previously paired credentials.
    return;
  }
  if (!WiFi.isConnected()) {
    if (online) {
      stopLogServer();
      ArduinoOTA.end();
      online = false;
      lastAttempt = now;
      report();
    }
    if (now - lastAttempt >= retryMs) {
      lastAttempt = now;
      WiFi.reconnect();
    }
    return;
  }
  if (!online) {
    ArduinoOTA.begin();
    MDNS.addServiceTxt("arduino", "tcp", "version", firmware);
    online = true;
    startLogServer();
    report();
  }
  if (change == Change::None) ArduinoOTA.handle();
  pollLogServer(firmware);
}
