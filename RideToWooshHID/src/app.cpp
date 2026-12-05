// The main loop: owns all state, turns button changes into keys and keeps
// the web UI informed.
#include "app_events.h"
#include "config.h"
#include "input/ride_link.h"
#include "net/wifi_manager.h"
#include "output/hid_keyboard.h"
#include "storage/config_store.h"
#include "update/updater.h"
#include "web/web_server.h"
#include "web/ws_messages.h"

namespace app {
namespace {

constexpr uint32_t STATE_EVERY_MS = 5000;      // refresh for uptime, battery, signal
constexpr uint32_t RESTART_DELAY_MS = 1500;    // time for the browser to get the news

QueueHandle_t events = nullptr;
QueueHandle_t buttonMasks = nullptr;

wsmsg::RideInfo ride;
uint32_t pressedMask = 0;
bool     hidWasConnected = false;
int      shownBattery = -1;
bool     stateDirty = true;
bool     buttonsDirty = false;
uint32_t lastState = 0;
uint32_t restartAt = 0;
bool     autoBlocked = false;      // the newest release failed to start before

void scheduleRestart() {
  if (!restartAt) restartAt = millis() + RESTART_DELAY_MS;
}

void applyConfig(const Event& e) {
  store::Settings& cfg = store::settings();
  if (e.cfg.autoUpdate >= 0) cfg.autoUpdate = e.cfg.autoUpdate;
  if (e.cfg.hold >= 0 && cfg.hold != (bool)e.cfg.hold) {
    cfg.hold = e.cfg.hold;
    hidkb::releaseAll();
  }
  if (e.cfg.hasApPass) strlcpy(cfg.apPass, e.cfg.apPass, sizeof cfg.apPass);
  store::saveSettings();
}

void handle(const Event& e) {
  switch (e.type) {
    case Ev::RideUp:
      ride.on = true;
      strlcpy(ride.name, e.ride.name, sizeof ride.name);
      strlcpy(ride.addr, e.ride.addr, sizeof ride.addr);
      break;
    case Ev::RideDown:
      ride = wsmsg::RideInfo();
      break;
    case Ev::WsHello:
      web::sendTo(e.client, wsmsg::state(ride));
      web::sendTo(e.client, wsmsg::mapping());
      web::sendTo(e.client, wsmsg::update(updater::status()));
      if (pressedMask) web::sendTo(e.client, wsmsg::pressed(pressedMask));
      if (wifi::online()) updater::requestCheck(false);   // someone opened the UI
      return;
    case Ev::SetMap:
      store::setAll(e.map);
      web::broadcast(wsmsg::mapping());
      return;
    case Ev::WifiSet:
      strlcpy(store::settings().ssid, e.wifi.ssid, sizeof store::settings().ssid);
      strlcpy(store::settings().pass, e.wifi.pass, sizeof store::settings().pass);
      store::saveSettings();
      wifi::applyCredentials();
      break;
    case Ev::WifiForget:
      store::settings().ssid[0] = 0;
      store::settings().pass[0] = 0;
      store::saveSettings();
      wifi::forget();
      break;
    case Ev::WifiScan:
      wifi::requestScan();
      return;
    case Ev::Config:
      applyConfig(e);
      break;
    case Ev::UpdateCheck:
      updater::requestCheck(true);
      return;
    case Ev::UpdateInstall:
      updater::requestInstall();
      return;
    case Ev::BtForget:
      hidkb::forgetPeers();
      break;
    case Ev::Restart:
      scheduleRestart();
      return;
  }
  stateDirty = true;
}

// Keys first; the browsers get only the newest mask.
void handleButtons(uint32_t mask, uint32_t now) {
  hidkb::update(mask, pressedMask, store::settings().hold, now);
  pressedMask = mask;
  buttonsDirty = true;
}

void publishState(uint32_t now) {
  bool hid = hidkb::connected();
  int battery = ridelink::battery();
  if (hid != hidWasConnected || battery != shownBattery || wifi::takeChanged()) stateDirty = true;
  hidWasConnected = hid;
  shownBattery = battery;

  if (!stateDirty && now - lastState < STATE_EVERY_MS) return;
  stateDirty = false;
  lastState = now;
  String json = wsmsg::state(ride);
  web::setStatus(json);
  web::broadcast(json);
}

}  // namespace

bool post(const Event& e, uint32_t waitMs) {
  return events && xQueueSend(events, &e, pdMS_TO_TICKS(waitMs)) == pdTRUE;
}

bool postButtons(uint32_t mask) {
  return buttonMasks && xQueueSend(buttonMasks, &mask, 0) == pdTRUE;
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== RideToWooshHID " FW_VERSION " ===");

  events = xQueueCreate(8, sizeof(Event));
  buttonMasks = xQueueCreate(32, sizeof(uint32_t));

  store::begin();
  hidkb::begin();          // starts the Bluetooth stack
  ridelink::begin();
  wifi::begin();
  web::begin();
  updater::begin();
}

void loop() {
  // Waiting on the button queue keeps the delay from button to key minimal.
  uint32_t mask;
  if (xQueueReceive(buttonMasks, &mask, pdMS_TO_TICKS(5)) == pdTRUE) {
    do handleButtons(mask, millis());
    while (xQueueReceive(buttonMasks, &mask, 0) == pdTRUE);
  }

  // Safety net: a change that did not fit into the queue is picked up here.
  uint32_t latest = ridelink::pressedMask();
  if (latest != pressedMask && uxQueueMessagesWaiting(buttonMasks) == 0) handleButtons(latest, millis());

  if (buttonsDirty) {
    buttonsDirty = false;
    if (web::clients()) web::broadcast(wsmsg::pressed(pressedMask));
  }

  uint32_t now = millis();
  hidkb::tick(now);

  Event e;
  while (xQueueReceive(events, &e, 0) == pdTRUE) handle(e);

  wifi::tick(now);
  store::tick(now);
  web::tick(now);
  updater::tick(now, wifi::online(), ride.on, store::settings().autoUpdate && !autoBlocked);

  String networks;
  if (wifi::takeScanResult(networks)) web::broadcast(wsmsg::scan(networks));

  if (updater::takeChanged()) {
    updater::Status st = updater::status();
    web::broadcast(wsmsg::update(st));
    // Do not install by itself a version that already failed to start.
    autoBlocked = st.latest[0] && strcmp(st.latest, store::failedUpdate()) == 0;
    if (st.state == updater::State::Done && !restartAt) {
      if (!st.manual) store::rememberUpdate(st.latest);
      scheduleRestart();
    }
  }
  publishState(now);

  if (restartAt && (int32_t)(now - restartAt) >= 0) {
    hidkb::releaseAll();
    store::flush();
    ESP.restart();
  }
}

}  // namespace app
