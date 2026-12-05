// Key tokens: the names under which a key is stored and shown ("k", "UP",
// "F5"). Plain C++ without hardware dependency (also tested on a PC).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace keymap {

constexpr size_t TOKEN_MAX = 8;   // including the terminating zero

// Checks a token and writes its canonical form (letters lower case, names
// upper case). An empty token means "no key" and is valid.
bool normalize(const char* in, char out[TOKEN_MAX]);

// Key code for the Bluetooth keyboard (as the keyboard library expects it:
// printable ASCII, or 136 + HID usage for the named keys). 0 = no key.
uint8_t keyCode(const char* token);

}  // namespace keymap
