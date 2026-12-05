// The Bluetooth keyboard towards the end device (PC, tablet, Apple TV).
// Only the main loop may call these functions.
#pragma once
#include <Arduino.h>

namespace hidkb {

// Starts the Bluetooth stack and the keyboard. Must run before the Ride link.
void begin();

bool connected();

// Address of the connected end device. Returns false if none is connected.
bool peer(char addr[18], bool& randomAddress);

// Sends key changes for a new button state. In hold mode a key stays down as
// long as its button; otherwise each press is a short tap.
void update(uint32_t pressed, uint32_t previous, bool holdMode, uint32_t now);
void tick(uint32_t now);
void releaseAll();

// Disconnects the end device and deletes all pairings.
void forgetPeers();

}  // namespace hidkb
