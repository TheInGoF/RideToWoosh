// Messages from the other tasks (Bluetooth, web server, updater) to the main
// loop. The main loop owns all state; everything else only posts events, so
// no state is shared between tasks.
#pragma once
#include <Arduino.h>

#include "input/buttons.h"
#include "output/keymap.h"

namespace app {

enum class Ev : uint8_t {
  RideUp, RideDown,                 // from the Ride link
  WsHello,                          // a browser connected
  SetMap,                           // key mapping
  WifiSet, WifiForget, WifiScan,    // Wi-Fi
  Config,                           // settings
  UpdateCheck, UpdateInstall,
  BtForget, Restart,
};

struct Event {
  Ev       type;
  uint32_t client;                  // WebSocket client, where it matters
  union {
    struct { char name[32]; char addr[18]; } ride;
    char map[buttons::COUNT][keymap::TOKEN_MAX];
    struct { char ssid[33]; char pass[65]; } wifi;
    struct {                        // -1 = leave unchanged
      int8_t autoUpdate;
      int8_t hold;
      bool   hasApPass;
      char   apPass[65];
    } cfg;
  };
};

// Both are safe to call from any task. They return false if the queue is
// still full after waiting `waitMs`.
bool post(const Event& e, uint32_t waitMs = 0);
bool postButtons(uint32_t pressedMask);

void setup();
void loop();

}  // namespace app
