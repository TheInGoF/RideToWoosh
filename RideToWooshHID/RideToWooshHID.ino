/*
  RideToWooshHID - ESP32-S3

  Reads the Zwift Ride handlebar controller over Bluetooth and types freely
  configurable keys as a Bluetooth keyboard (for MyWhoosh, Zwift, Rouvy, ...).
  Set-up, key mapping and firmware updates happen in the built-in web UI.

  The code lives in src/, sorted by topic:
    input/    buttons, Ride protocol, Bluetooth link to the Ride
    output/   key codes, Bluetooth keyboard
    storage/  key mapping and settings in flash
    net/      Wi-Fi, access point, name in the network
    web/      web server, live connection, embedded pages
    update/   firmware update from GitHub

  Build: see README.md (PlatformIO or Arduino IDE).
*/
#include "src/app_events.h"

void setup() { app::setup(); }
void loop() { app::loop(); }
