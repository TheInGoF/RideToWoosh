// Bluetooth link to the Zwift Ride handlebar: scan, connect, handshake,
// reconnect. Runs in its own task and reports to the main loop through
// app::post() and app::postButtons().
#pragma once
#include <Arduino.h>

namespace ridelink {

// Call after hidkb::begin() (which starts the Bluetooth stack).
void begin();

// Battery level of the Ride in percent, -1 if unknown.
int battery();

}  // namespace ridelink
