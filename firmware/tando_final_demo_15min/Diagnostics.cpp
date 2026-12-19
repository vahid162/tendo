#include "Diagnostics.h"
#include "SerialCommands.h"
#include "Touch.h"
#include "Wireless.h"
#include <NetworkServer.h>
#include <NetworkClient.h>
#include <HMACBuilder.h>
#include <SHA2Builder.h>
#include <lwip/sockets.h>
#include <mbedtls/ssl.h>
#include <psa/crypto.h>

namespace {
// Arduino loop only. Never wait for a reader, and never call from an ISR.
constexpr size_t capacity = 4096;
uint8_t history[capacity], output[8192];
size_t endAt, kept, queued, inFlight;
bool ready, connected, liveIds, overflow, armReset, replyOnly;
uint32_t opened, lastSent, resetAt, lastActivity;
char command[210];
size_t used;
NetworkServer server(3233, 1);
NetworkClient client;
mbedtls_ssl_config config;
mbedtls_ssl_context tls;
int peer = -1;

void enqueue(const uint8_t *data, size_t n) {
  if (!connected) return;
  if (n > sizeof output - queued) { overflow = true; return; }
  memcpy(output + queued, data, n);
  queued += n;
}
void message(const char *text) {
  enqueue((const uint8_t *)text, strlen(text));
}

class Mirror : public Print {
public:
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t *data, size_t n) override {
    if (!replyOnly) {
      Serial.write(data, n);
      for (size_t i = 0; i < n; ++i) {
        history[endAt] = data[i];
        endAt = (endAt + 1) % capacity;
        if (kept < capacity) ++kept;
      }
    }
    enqueue(data, n);
    return n;
  }
} mirror;

void replay() {
  message("--- HISTORY ---\n");
  if (kept == capacity) enqueue(history + endAt, capacity - endAt);
  enqueue(history, endAt);
  message("\n--- LIVE ---\n");
}

void closePeer() {
  if (peer >= 0) {
    client.stop();
    mbedtls_ssl_free(&tls);
    peer = -1;
  }
  connected = liveIds = overflow = armReset = false;
  used = queued = inFlight = 0;
  memset(command, 0, sizeof command);
  memset(output, 0, sizeof output);
}

int sendBytes(void *, const unsigned char *data, size_t n) {
  int rc = send(peer, data, n, MSG_DONTWAIT);
  if (rc < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return MBEDTLS_ERR_SSL_WANT_WRITE;
  return rc > 0 ? rc : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}
int receiveBytes(void *, unsigned char *data, size_t n) {
  int rc = recv(peer, data, n, MSG_DONTWAIT);
  if (rc < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return MBEDTLS_ERR_SSL_WANT_READ;
  return rc >= 0 ? rc : MBEDTLS_ERR_SSL_INTERNAL_ERROR;
}
bool pending(int rc) {
  return rc == MBEDTLS_ERR_SSL_WANT_READ || rc == MBEDTLS_ERR_SSL_WANT_WRITE;
}

void dispatch(uint32_t now) {
  bool confirmed = armReset && now - resetAt < 10000;
  armReset = false;
  if (used == 1 && strchr("p12sulweghrbit?", command[0])) {
    runDemoCommand(command[0], now);
  } else if (!strcmp(command, "n")) {
    reportNetwork();
  } else if (!strcmp(command, "history")) {
    replay();
  } else if (!strcmp(command, "cards")) {
    liveIds = true;
    message("LIVE CARD IDS ON FOR THIS SESSION\n");
  } else if (!strcmp(command, "D")) {
    armReset = true;
    resetAt = now;
    message("RESET PENDING\n");
  } else if (confirmed && !strcmp(command, "CONFIRM RESET")) {
    runDemoCommand('D', now);
    message("RESET DONE\n");
  } else if (!strcmp(command, "reboot")) {
    message(requestRestart() ? "RESTART SCHEDULED\n" : "BUSY\n");
  } else if (!strncmp(command, "wifi ", 5)) {
    message(requestNetworkTrial(command + 5) ? "WIFI TRIAL 120s\n" : "WIFI REJECTED\n");
  } else if (!strcmp(command, "confirm-wifi")) {
    message(confirmNetworkTrial() ? "WIFI SAVED\n" : "WIFI NOT SAVED\n");
  } else message("INVALID COMMAND\n");
  message("TANDO END\n");
}

void snapshot(const char *version, uint32_t now) {
  replyOnly = true;
  mirror.printf("TANDO CONSOLE v%s uptime=%lu ms heap=%u\n", version, (unsigned long)now, ESP.getFreeHeap());
  reportNetwork();
  if (trialActive()) message("WIFI TRIAL ACTIVE\n");
  printDemoStatus(now);
  printTouchDiagnostics(now);
  message("TANDO READY\n");
  replyOnly = false;
}
} // namespace

Print &tandoLog = mirror;

void logLiveCard(const uint8_t *uid, size_t count) {
  if (!connected || !liveIds) return;
  replyOnly = true;
  mirror.print("RFID UID:");
  for (size_t i = 0; i < count; ++i) mirror.printf(" %02X", uid[i]);
  mirror.println();
  replyOnly = false;
}

void configureLogServer(const char *verifier) {
  // Domain-separate the console PSK from the random OTA credential.
  static const unsigned char identity[] = "tando-debug";
  static const int suites[] = {MBEDTLS_TLS_PSK_WITH_AES_128_GCM_SHA256, 0};
  if (psa_crypto_init() != PSA_SUCCESS) return;
  mbedtls_ssl_config_init(&config);
  if (mbedtls_ssl_config_defaults(&config, MBEDTLS_SSL_IS_SERVER, MBEDTLS_SSL_TRANSPORT_STREAM,
                                  MBEDTLS_SSL_PRESET_DEFAULT) != 0) return;
  mbedtls_ssl_conf_ciphersuites(&config, suites);
  mbedtls_ssl_conf_min_tls_version(&config, MBEDTLS_SSL_VERSION_TLS1_2);
  mbedtls_ssl_conf_max_tls_version(&config, MBEDTLS_SSL_VERSION_TLS1_2);
  SHA256Builder sha;
  HMACBuilder mac(&sha);
  mac.setKey(verifier);
  mac.begin();
  mac.add("tando/debug/tls-psk/v1");
  mac.calculate();
  uint8_t key[32];
  mac.getBytes(key);
  ready = mbedtls_ssl_conf_psk(&config, key, sizeof key, identity, sizeof identity - 1) == 0;
  memset(key, 0, sizeof key);
}

void startLogServer() {
  if (ready) server.begin();
  if (!ready || !server) Serial.println("WARNING: Tando console unavailable");
}

void stopLogServer() {
  closePeer();
  server.end();
}

void pollLogServer(const char *version) {
  if (!ready || !server) return;
  uint32_t now = millis();
  if (peer < 0) {
    if (!server.hasClient()) return;
    client = server.accept();
    peer = client.fd();
    if (peer < 0) return;
    mbedtls_ssl_init(&tls);
    if (mbedtls_ssl_setup(&tls, &config) != 0) { closePeer(); return; }
    mbedtls_ssl_set_bio(&tls, nullptr, sendBytes, receiveBytes, nullptr);
    opened = lastSent = lastActivity = now;
  }
  if (!connected) {
    if (now - opened > 5000) { closePeer(); return; }
    int rc = mbedtls_ssl_handshake(&tls);
    if (pending(rc)) return;
    if (rc != 0) { closePeer(); return; }
    connected = true;
    snapshot(version, now);
  }
  if (overflow || (queued && now - lastSent > 15000) || now - lastActivity > 90000) {
    closePeer();
    return;
  }
  if (!inFlight) {
    uint8_t buf[224];
    int rc = mbedtls_ssl_read(&tls, buf, sizeof buf);
    if (rc <= 0 && !pending(rc)) { closePeer(); return; }
    if (rc > 0) lastActivity = now;
    for (int i = 0; i < rc; ++i) {
      if (buf[i] == '\n') {
        command[used] = 0;
        if (used && strcmp(command, "ping")) dispatch(now);
        memset(command, 0, sizeof command);
        used = 0;
      } else if (buf[i] < 32 || buf[i] > 126 || used >= sizeof command - 1) {
        closePeer();
        return;
      } else command[used++] = (char)buf[i];
    }
    if (!queued && now - lastSent >= 10000) message("TANDO ALIVE\n");
    inFlight = queued > 1024 ? 1024 : queued;
  }
  // mbedTLS requires identical write arguments on retry.
  if (!inFlight) return;
  int written = mbedtls_ssl_write(&tls, output, inFlight);
  if (pending(written)) return;
  if (written <= 0) { closePeer(); return; }
  queued -= written;
  memmove(output, output + written, queued);
  inFlight = 0;
  lastSent = now;
}
