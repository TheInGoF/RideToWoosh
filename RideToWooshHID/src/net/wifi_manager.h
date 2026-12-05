// Wi-Fi: joins the saved home network and is reachable there as
// http://ridetowoosh.local. Without a saved network, or while it cannot be
// reached, the stick opens its own access point with a captive portal.
// Only the main loop may call these functions.
#pragma once
#include <Arduino.h>

namespace wifi {

enum class Sta : uint8_t { None, Connecting, Connected, Failed };
enum class Fail : uint8_t { None, Auth, NotFound, Other };

struct Info {
  Sta     sta = Sta::None;
  Fail    fail = Fail::None;
  bool    ap = false;
  uint8_t apClients = 0;
  int8_t  rssi = 0;
  char    ip[16] = "";
};

void begin();
void tick(uint32_t now);

const Info& info();
bool online();                 // connected to the home network
bool takeChanged();            // true once after the state changed

void applyCredentials();       // connect with the credentials in the store
void forget();                 // credentials were removed from the store

void requestScan();
bool takeScanResult(String& json);   // JSON array of {ssid, rssi, lock}

}  // namespace wifi
