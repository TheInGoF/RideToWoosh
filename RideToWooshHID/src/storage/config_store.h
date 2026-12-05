// Persistent data: key mapping, Wi-Fi credentials and settings. It lives in
// the dedicated "cfg" NVS partition, apart from the system NVS that the
// Bluetooth stack writes to. Only the main loop may call these functions.
#pragma once
#include <Arduino.h>

#include "../input/buttons.h"
#include "../output/keymap.h"

namespace store {

struct Settings {
  bool autoUpdate = false;   // install new firmware without asking
  bool hold = false;         // keep the key down while the button is held
  char ssid[33] = "";
  char pass[65] = "";
  char apPass[65] = "";      // empty = default password
};

void begin();

Settings& settings();
void saveSettings();         // writes immediately

const char* key(size_t button);
// Returns true if something changed. The mapping is written to flash a
// moment later (see tick), so a burst of changes costs a single write.
bool setAll(const char map[buttons::COUNT][keymap::TOKEN_MAX]);

// Update bookkeeping. rememberUpdate() notes the version the stick is about
// to boot into. If a different version is running at the next start, that
// update did not survive (the bootloader rolled it back), and failedUpdate()
// names it until a newer attempt replaces it.
void rememberUpdate(const char* version);
const char* failedUpdate();

void tick(uint32_t now);
void flush();                // write a pending mapping now (before a restart)

}  // namespace store
