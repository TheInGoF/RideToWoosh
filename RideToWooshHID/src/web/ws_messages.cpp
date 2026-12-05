#include "ws_messages.h"

#include <ArduinoJson.h>

#include "../app_events.h"
#include "../config.h"
#include "../input/ride_link.h"
#include "../net/wifi_manager.h"
#include "../output/hid_keyboard.h"
#include "../storage/config_store.h"
#include "../update/updater.h"
#include "../util/utf8.h"

namespace wsmsg {
namespace {

void postSimple(app::Ev type, uint32_t client) {
  app::Event e{};
  e.type = type;
  e.client = client;
  app::post(e);
}

// Copies a JSON string into a fixed buffer. False if missing or too long.
bool copy(const char* s, char* out, size_t size) {
  if (!s || strlen(s) >= size) return false;
  strcpy(out, s);
  return true;
}

String toString(const JsonDocument& doc) {
  String out;
  serializeJson(doc, out);
  return out;
}

const char* name(wifi::Sta s) {
  switch (s) {
    case wifi::Sta::Connecting: return "connecting";
    case wifi::Sta::Connected:  return "connected";
    case wifi::Sta::Failed:     return "failed";
    default:                    return "none";
  }
}

const char* name(wifi::Fail f) {
  switch (f) {
    case wifi::Fail::Auth:     return "auth";
    case wifi::Fail::NotFound: return "notfound";
    case wifi::Fail::Other:    return "other";
    default:                   return "";
  }
}

const char* name(updater::State s) {
  switch (s) {
    case updater::State::Checking:    return "checking";
    case updater::State::UpToDate:    return "uptodate";
    case updater::State::Available:   return "available";
    case updater::State::Downloading: return "downloading";
    case updater::State::Done:        return "done";
    case updater::State::Error:       return "error";
    default:                          return "idle";
  }
}

}  // namespace

void onConnect(uint32_t client) { postSimple(app::Ev::WsHello, client); }

void onMessage(uint32_t client, const uint8_t* data, size_t len) {
  JsonDocument doc;
  if (deserializeJson(doc, data, len)) return;
  const char* t = doc["t"] | "";
  app::Event e{};
  e.client = client;

  if (!strcmp(t, "setmap")) {
    // Buttons that are not mentioned get no key.
    e.type = app::Ev::SetMap;
    for (size_t i = 0; i < buttons::COUNT; i++) {
      if (!keymap::normalize(doc["map"][buttons::TABLE[i].id] | "", e.map[i])) return;
    }
  } else if (!strcmp(t, "wifi")) {
    e.type = app::Ev::WifiSet;
    if (!copy(doc["ssid"] | "", e.wifi.ssid, sizeof e.wifi.ssid) || !e.wifi.ssid[0]) return;
    if (!copy(doc["pass"] | "", e.wifi.pass, sizeof e.wifi.pass)) return;
  } else if (!strcmp(t, "cfg")) {
    e.type = app::Ev::Config;
    e.cfg.autoUpdate = doc["autoUpdate"].is<bool>() ? (int8_t)doc["autoUpdate"].as<bool>() : -1;
    e.cfg.hold = doc["hold"].is<bool>() ? (int8_t)doc["hold"].as<bool>() : -1;
    if (doc["apPass"].is<const char*>()) {
      size_t n = strlen(doc["apPass"] | "");
      if (n < 8 || !copy(doc["apPass"] | "", e.cfg.apPass, sizeof e.cfg.apPass)) return;
      e.cfg.hasApPass = true;
    }
  } else if (!strcmp(t, "scan"))        { e.type = app::Ev::WifiScan; }
  else if (!strcmp(t, "wifi_forget"))   { e.type = app::Ev::WifiForget; }
  else if (!strcmp(t, "upd_check"))     { e.type = app::Ev::UpdateCheck; }
  else if (!strcmp(t, "upd_install"))   { e.type = app::Ev::UpdateInstall; }
  else if (!strcmp(t, "bt_forget"))     { e.type = app::Ev::BtForget; }
  else if (!strcmp(t, "restart"))       { e.type = app::Ev::Restart; }
  else return;

  app::post(e);
}

String state(const RideInfo& ride) {
  const store::Settings& cfg = store::settings();
  const wifi::Info& net = wifi::info();
  JsonDocument doc;
  doc["t"] = "state";
  doc["fw"] = FW_VERSION;
  doc["host"] = HOSTNAME;
  doc["repo"] = UPDATE_REPO;
  doc["up"] = millis() / 1000;
  doc["heap"] = ESP.getFreeHeap();

  JsonObject r = doc["ride"].to<JsonObject>();
  r["on"] = ride.on;
  if (ride.on) {
    r["name"] = utf8::valid(ride.name) ? ride.name : "Zwift Ride";
    r["addr"] = ride.addr;
    int battery = ridelink::battery();
    if (battery >= 0) r["batt"] = battery;
  }

  JsonObject h = doc["hid"].to<JsonObject>();
  char addr[18];
  bool randomAddress = false;
  h["on"] = hidkb::connected();
  h["name"] = DEVICE_NAME;
  if (hidkb::peer(addr, randomAddress)) {
    h["addr"] = addr;
    h["priv"] = randomAddress;
  }

  JsonObject w = doc["wifi"].to<JsonObject>();
  w["sta"] = name(net.sta);
  w["fail"] = name(net.fail);
  w["ssid"] = cfg.ssid;
  w["ip"] = net.ip;
  w["rssi"] = net.rssi;
  w["ap"] = net.ap;
  w["apSsid"] = DEVICE_NAME;
  w["apClients"] = net.apClients;

  JsonObject c = doc["cfg"].to<JsonObject>();
  c["autoUpdate"] = cfg.autoUpdate;
  c["hold"] = cfg.hold;
  c["apPassSet"] = cfg.apPass[0] != 0;
  c["ota"] = updater::supported();
  c["failedVersion"] = store::failedUpdate();
  return toString(doc);
}

String mapping() {
  JsonDocument doc;
  doc["t"] = "map";
  JsonObject map = doc["map"].to<JsonObject>();
  for (size_t i = 0; i < buttons::COUNT; i++) map[buttons::TABLE[i].id] = store::key(i);
  return toString(doc);
}

String pressed(uint32_t mask) {
  JsonDocument doc;
  doc["t"] = "btn";
  JsonArray on = doc["on"].to<JsonArray>();
  for (size_t i = 0; i < buttons::COUNT; i++) {
    if (mask & (1u << i)) on.add(buttons::TABLE[i].id);
  }
  return toString(doc);
}

String update() {
  updater::Status st = updater::status();
  utf8::trim(st.notes);            // the notes may be cut inside a character
  JsonDocument doc;
  doc["t"] = "upd";
  doc["s"] = name(st.state);
  doc["latest"] = st.latest;
  doc["notes"] = st.notes;
  doc["pct"] = st.percent;
  doc["err"] = st.error;
  return toString(doc);
}

String scan(const String& networksJson) {
  return "{\"t\":\"scan\",\"nets\":" + networksJson + "}";
}

}  // namespace wsmsg
