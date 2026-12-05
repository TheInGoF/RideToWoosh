#include "config_store.h"

#include <Preferences.h>
#include <esp_partition.h>
#include <nvs_flash.h>

#include "../config.h"

namespace store {
namespace {

const char* const PARTITION = "cfg";
const char* const NAMESPACE = "zrhid";
const char* const KEY_INIT  = "init";      // set once the mapping was stored
constexpr uint32_t SAVE_DELAY_MS = 1000;

Preferences prefs;
const char* partition = nullptr;           // nullptr = default NVS
Settings    cfg;
char        keys[buttons::COUNT][keymap::TOKEN_MAX];
char        failedVersion[16] = "";
bool        dirty = false;
uint32_t    dirtySince = 0;

bool open() { return prefs.begin(NAMESPACE, false, partition); }

// Use the own partition if it exists; otherwise fall back to the system NVS
// (the board was flashed without the bundled partitions.csv).
void selectPartition() {
  if (!esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                ESP_PARTITION_SUBTYPE_DATA_NVS, PARTITION)) {
    Serial.println("[cfg] no 'cfg' partition, using the system NVS");
    return;
  }
  esp_err_t err = nvs_flash_init_partition(PARTITION);
  if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    Serial.println("[cfg] formatting 'cfg'");
    nvs_flash_erase_partition(PARTITION);
    err = nvs_flash_init_partition(PARTITION);
  }
  if (err != ESP_OK) {
    Serial.printf("[cfg] init failed (%s), using the system NVS\n", esp_err_to_name(err));
    return;
  }
  partition = PARTITION;
}

void readString(const char* name, char* out, size_t size) {
  out[0] = 0;
  if (prefs.isKey(name)) prefs.getString(name, out, size);
}

void setDefaults() {
  static const struct { const char* id; const char* token; } DEFAULTS[] = {
    {"LEFT_BTN", "LEFT"}, {"UP_BTN", "UP"}, {"RIGHT_BTN", "RIGHT"}, {"DOWN_BTN", "DOWN"},
    {"SHFT_UP_L_BTN", "i"}, {"SHFT_DN_L_BTN", "k"},     // MyWhoosh: I / K shift
    {"SHFT_UP_R_BTN", "i"}, {"SHFT_DN_R_BTN", "k"},
  };
  for (const auto& d : DEFAULTS) {
    int i = buttons::indexOf(d.id);
    if (i >= 0) strlcpy(keys[i], d.token, keymap::TOKEN_MAX);
  }
}

void load() {
  if (!open()) {
    Serial.println("[cfg] cannot open storage, using defaults");
    setDefaults();
    return;
  }
  bool any = false;
  for (size_t i = 0; i < buttons::COUNT; i++) {
    char raw[16];
    readString(buttons::TABLE[i].id, raw, sizeof raw);
    if (prefs.isKey(buttons::TABLE[i].id)) any = true;
    if (!keymap::normalize(raw, keys[i])) keys[i][0] = 0;
  }
  // First start only. A mapping the user emptied on purpose stays empty.
  if (!any && !prefs.isKey(KEY_INIT)) setDefaults();

  cfg.autoUpdate = prefs.getBool("auto_upd", false);
  cfg.hold = prefs.getBool("hold", false);
  readString("w_ssid", cfg.ssid, sizeof cfg.ssid);
  readString("w_pass", cfg.pass, sizeof cfg.pass);
  readString("ap_pass", cfg.apPass, sizeof cfg.apPass);
  readString("upd_try", failedVersion, sizeof failedVersion);
  if (strcmp(failedVersion, FW_VERSION) == 0) {   // the update arrived: forget the note
    failedVersion[0] = 0;
    prefs.remove("upd_try");
  }
  prefs.end();
}

}  // namespace

void begin() {
  selectPartition();
  load();
}

Settings& settings() { return cfg; }

void saveSettings() {
  if (!open()) return;
  prefs.putBool("auto_upd", cfg.autoUpdate);
  prefs.putBool("hold", cfg.hold);
  prefs.putString("w_ssid", cfg.ssid);
  prefs.putString("w_pass", cfg.pass);
  prefs.putString("ap_pass", cfg.apPass);
  prefs.end();
}

const char* key(size_t button) {
  return button < buttons::COUNT ? keys[button] : "";
}

static void markDirty() {
  dirty = true;
  dirtySince = millis();
}

static bool setKey(size_t button, const char* token) {
  char t[keymap::TOKEN_MAX];
  if (button >= buttons::COUNT || !keymap::normalize(token, t)) return false;
  if (strcmp(keys[button], t) == 0) return false;
  strcpy(keys[button], t);
  markDirty();
  return true;
}

bool setAll(const char map[buttons::COUNT][keymap::TOKEN_MAX]) {
  bool changed = false;
  for (size_t i = 0; i < buttons::COUNT; i++) changed |= setKey(i, map[i]);
  return changed;
}

void rememberUpdate(const char* version) {
  if (!open()) return;
  prefs.putString("upd_try", version);
  prefs.end();
}

const char* failedUpdate() { return failedVersion; }

void flush() {
  if (!dirty) return;
  dirty = false;
  if (!open()) return;
  for (size_t i = 0; i < buttons::COUNT; i++) prefs.putString(buttons::TABLE[i].id, keys[i]);
  prefs.putBool(KEY_INIT, true);
  prefs.end();
  Serial.println("[cfg] mapping saved");
}

void tick(uint32_t now) {
  if (dirty && (int32_t)(now - dirtySince) >= (int32_t)SAVE_DELAY_MS) flush();
}

}  // namespace store
