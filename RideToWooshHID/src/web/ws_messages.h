// The WebSocket protocol between the stick and the web UI (JSON, field "t"
// is the message type).
//
//   stick -> browser
//     state  connections, Wi-Fi, settings, device info
//     map    {"map": {"LEFT_BTN": "a", ...}}
//     btn    {"on": ["A_BTN", ...]}            buttons currently pressed
//     upd    update status and progress
//     scan   {"nets": [{"ssid", "rssi", "lock"}]}
//
//   browser -> stick
//     setmap {map} · scan · wifi {ssid, pass} · wifi_forget
//     cfg {autoUpdate?, hold?, apPass?} · upd_check · upd_install
//     bt_forget · restart
#pragma once
#include <Arduino.h>
#include "../update/updater.h"

namespace wsmsg {

// Incoming, called in the web server task: they only post events to the loop.
void onConnect(uint32_t client);
void onMessage(uint32_t client, const uint8_t* data, size_t len);

// Outgoing, built in the main loop.
struct RideInfo {
  bool on = false;
  char name[32] = "";
  char addr[18] = "";
};
String state(const RideInfo& ride);
String mapping();
String pressed(uint32_t mask);
String update(updater::Status st);
String scan(const String& networksJson);

}  // namespace wsmsg
