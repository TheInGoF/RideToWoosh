// UTF-8 checks. Texts from outside (release notes cut to size, Wi-Fi and
// Bluetooth names) must be valid UTF-8 before they go to the browser: a
// WebSocket text frame with a broken character closes the connection.
// Plain C++ (tested on a PC).
#pragma once
#include <stddef.h>

namespace utf8 {

// Length in bytes of the longest valid UTF-8 start of `text`.
size_t validPrefix(const char* text);

// Cuts `text` after its last complete, valid character.
void trim(char* text);

inline bool valid(const char* text) { return text && text[validPrefix(text)] == 0; }

}  // namespace utf8
