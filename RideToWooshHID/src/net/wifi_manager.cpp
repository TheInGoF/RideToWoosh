#include "wifi_manager.h"

#include <ArduinoJson.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <atomic>

#include "../config.h"
#include "../storage/config_store.h"
#include "../util/utf8.h"

namespace wifi {
namespace {

constexpr uint32_t ATTEMPT_TIMEOUT_MS = 15000;
constexpr uint32_t RETRY_MS = 20000;
constexpr uint32_t AP_LINGER_MS = 10000;      // AP stays this long after the home network is up
constexpr uint32_t AP_MAX_LINGER_MS = 300000; // ... or until the last AP client left, at most this
constexpr size_t   SCAN_MAX = 15;

DNSServer dns;
Info      state;
bool      changed = true;
bool      attempting = false;
bool      userAttempt = false;     // started from the web UI: show the result
bool      startNow = false;        // begin an attempt in the next tick()
Fail      lastFail = Fail::None;
uint32_t  reconnectAt = 0;         // retry inside the running attempt, 0 = none
bool      mdnsUp = false;
uint32_t  attemptStart = 0;
uint32_t  nextTry = 0;
uint32_t  connectedAt = 0;
uint32_t  lastPoll = 0;
bool      scanning = false;
bool      scanReady = false;
String    scanJson;

// Set by the Wi-Fi event task, consumed in tick().
std::atomic<bool>    evGotIp{false};
std::atomic<uint8_t> evLostReason{0};

bool hasCredentials() { return store::settings().ssid[0] != 0; }

void onEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    evGotIp = true;
  } else if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    uint8_t reason = info.wifi_sta_disconnected.reason;
    evLostReason = reason ? reason : (uint8_t)WIFI_REASON_UNSPECIFIED;
  }
}

Fail classify(uint8_t reason) {
  switch (reason) {
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_AUTH_EXPIRE:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_MIC_FAILURE:
      return Fail::Auth;
    case WIFI_REASON_NO_AP_FOUND:
      return Fail::NotFound;
    default:
      return Fail::Other;
  }
}

void startAp() {
  if (state.ap) return;
  const char* pass = store::settings().apPass;
  if (strlen(pass) < 8) pass = AP_DEFAULT_PASS;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(DEVICE_NAME, pass);
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", WiFi.softAPIP());         // captive portal: every name leads here
  state.ap = true;
  changed = true;
  Serial.printf("[wifi] access point '%s' at http://%s\n", DEVICE_NAME,
                WiFi.softAPIP().toString().c_str());
}

void stopAp() {
  if (!state.ap) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  state.ap = false;
  state.apClients = 0;
  changed = true;
  Serial.println("[wifi] access point off");
}

void startAttempt(uint32_t now) {
  const store::Settings& cfg = store::settings();
  WiFi.disconnect();
  WiFi.begin(cfg.ssid, cfg.pass[0] ? cfg.pass : nullptr);
  attempting = true;
  startNow = false;
  lastFail = Fail::None;
  reconnectAt = 0;
  attemptStart = now;
  evGotIp = false;
  evLostReason = 0;
  state.sta = Sta::Connecting;
  state.fail = Fail::None;
  changed = true;
  Serial.printf("[wifi] connecting to '%s'\n", cfg.ssid);
}

void attemptFailed(uint32_t now, Fail why) {
  attempting = false;
  userAttempt = false;
  WiFi.disconnect();              // stop searching, it would disturb the access point
  state.sta = Sta::Failed;
  state.fail = why;
  state.ip[0] = 0;
  nextTry = now + RETRY_MS;
  changed = true;
  Serial.printf("[wifi] not connected (%d)\n", (int)why);
  startAp();                      // the way back in
}

void onConnected(uint32_t now) {
  attempting = false;
  userAttempt = false;
  state.sta = Sta::Connected;
  state.fail = Fail::None;
  strlcpy(state.ip, WiFi.localIP().toString().c_str(), sizeof state.ip);
  state.rssi = WiFi.RSSI();
  connectedAt = now;
  changed = true;
  if (!mdnsUp && MDNS.begin(HOSTNAME)) {
    MDNS.addService("http", "tcp", 80);
    mdnsUp = true;
  }
  Serial.printf("[wifi] connected, http://%s.local or http://%s\n", HOSTNAME, state.ip);
}

void finishScan(int count) {
  JsonDocument doc;
  JsonArray list = doc.to<JsonArray>();
  // Strongest first; a network with several access points appears once.
  for (size_t added = 0; added < SCAN_MAX; added++) {
    int best = -1;
    for (int i = 0; i < count; i++) {
      String ssid = WiFi.SSID(i);
      if (ssid.isEmpty() || !utf8::valid(ssid.c_str())) continue;
      bool listed = false;
      for (JsonObject n : list) listed |= ssid == n["ssid"].as<const char*>();
      if (!listed && (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best))) best = i;
    }
    if (best < 0) break;
    JsonObject n = list.add<JsonObject>();
    n["ssid"] = WiFi.SSID(best);
    n["rssi"] = WiFi.RSSI(best);
    n["lock"] = WiFi.encryptionType(best) != WIFI_AUTH_OPEN;
  }
  scanJson = "";
  serializeJson(doc, scanJson);
  WiFi.scanDelete();
  scanning = false;
  scanReady = true;
}

}  // namespace

void begin() {
  WiFi.persistent(false);          // credentials live in the own store
  WiFi.setHostname(HOSTNAME);
  WiFi.onEvent(onEvent);
  WiFi.setAutoReconnect(false);    // reconnecting is handled in tick()
  if (hasCredentials()) {
    WiFi.mode(WIFI_STA);
    startNow = true;
  } else {
    startAp();
  }
}

void tick(uint32_t now) {
  if (state.ap) dns.processNextRequest();

  if (evGotIp.exchange(false)) onConnected(now);

  uint8_t reason = evLostReason.exchange(0);
  // "Left on purpose" is the echo of our own WiFi.disconnect() calls.
  if (reason && reason != WIFI_REASON_ASSOC_LEAVE) {
    if (state.sta == Sta::Connected) {         // link lost: try again at once
      state.sta = Sta::Connecting;
      state.ip[0] = 0;
      startNow = true;
      changed = true;
      Serial.printf("[wifi] connection lost (%d)\n", reason);
    } else if (attempting) {
      // One refusal can be a hiccup of the router. Give up early only when
      // the same clear reason comes twice; otherwise retry until the timeout.
      Fail why = classify(reason);
      bool repeated = why != Fail::Other && why == lastFail;
      lastFail = why;
      if (repeated) attemptFailed(now, why);
      else reconnectAt = (now + 500) | 1;
    }
  }
  if (attempting && reconnectAt && (int32_t)(now - reconnectAt) >= 0) {
    reconnectAt = 0;
    const store::Settings& cfg = store::settings();
    WiFi.begin(cfg.ssid, cfg.pass[0] ? cfg.pass : nullptr);
  }
  if (attempting && (int32_t)(now - attemptStart) > (int32_t)ATTEMPT_TIMEOUT_MS) {
    attemptFailed(now, lastFail == Fail::None ? Fail::Other : lastFail);
  }
  if (startNow && hasCredentials() && !attempting) startAttempt(now);

  if (scanning) {
    int n = WiFi.scanComplete();
    if (n != WIFI_SCAN_RUNNING) finishScan(n < 0 ? 0 : n);
  }

  if (now - lastPoll < 1000) return;
  lastPoll = now;

  if (state.ap) {
    uint8_t clients = WiFi.softAPgetStationNum();
    if (clients != state.apClients) { state.apClients = clients; changed = true; }
  }

  if (state.sta == Sta::Connected) {
    int8_t rssi = WiFi.RSSI();
    if (abs(rssi - state.rssi) >= 5) { state.rssi = rssi; changed = true; }
    uint32_t up = now - connectedAt;
    if (state.ap && ((up > AP_LINGER_MS && state.apClients == 0) || up > AP_MAX_LINGER_MS)) stopAp();
    return;
  }

  // Not connected: try again, but not while someone uses the access point
  // (each attempt interrupts it briefly).
  if (hasCredentials() && !attempting && !scanning && (int32_t)(now - nextTry) >= 0 &&
      (state.apClients == 0 || userAttempt)) {
    startAttempt(now);
  }
}

const Info& info() { return state; }
bool online() { return state.sta == Sta::Connected; }

bool takeChanged() {
  bool c = changed;
  changed = false;
  return c;
}

void applyCredentials() {
  userAttempt = true;
  attempting = false;
  if (scanning) { WiFi.scanDelete(); scanning = false; }
  startNow = true;                 // tick() starts it, with its own clock
  state.sta = Sta::Connecting;
  state.fail = Fail::None;
  changed = true;
}

void forget() {
  attempting = false;
  startNow = false;
  userAttempt = false;
  WiFi.disconnect(false, true);
  state.sta = Sta::None;
  state.fail = Fail::None;
  state.ip[0] = 0;
  changed = true;
  startAp();
}

void requestScan() {
  if (scanning) return;
  if (attempting) attemptFailed(millis(), Fail::Other);   // a scan needs the radio
  if (WiFi.getMode() == WIFI_MODE_NULL) WiFi.mode(WIFI_STA);
  scanReady = false;
  scanning = WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING;
  if (!scanning) { scanJson = "[]"; scanReady = true; }
}

bool takeScanResult(String& json) {
  if (!scanReady) return false;
  scanReady = false;
  json = scanJson;
  scanJson = "";
  return true;
}

}  // namespace wifi
