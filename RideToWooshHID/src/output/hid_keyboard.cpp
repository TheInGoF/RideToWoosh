#include "hid_keyboard.h"

#include <NimBLEDevice.h>
#include <NimBleKeyboard.h>

#include "../config.h"
#include "../input/buttons.h"
#include "../storage/config_store.h"
#include "keymap.h"

namespace hidkb {
namespace {

constexpr uint32_t TAP_MS = 40;      // how long a tapped key stays down
constexpr size_t   SLOTS  = 6;       // a HID report carries six keys

struct Slot {
  uint8_t  code = 0;                 // 0 = free
  uint32_t owners = 0;               // buttons holding this key (hold mode)
  uint32_t releaseAt = 0;            // tap mode: when to release
  bool     tap = false;
};

BleKeyboard keyboard(DEVICE_NAME, "RideToWoosh", 100);
Slot slots[SLOTS];
bool wasConnected = false;

Slot* find(uint8_t code) {
  for (Slot& s : slots) if (s.code == code) return &s;
  return nullptr;
}

void release(Slot& s) {
  keyboard.release(s.code);
  s = Slot();
}

void releaseEverything() {
  keyboard.releaseAll();
  for (Slot& s : slots) s = Slot();
}

// False while no training device is connected; forgets keys that were down.
bool linkReady() {
  bool now = keyboard.isConnected();
  if (!now && wasConnected) releaseEverything();
  wasConnected = now;
  return now;
}

}  // namespace

void begin() {
  keyboard.begin();
  Serial.println("[hid] keyboard advertising as '" DEVICE_NAME "'");
}

bool connected() { return keyboard.isConnected(); }

bool peer(char addr[18], bool& randomAddress) {
  NimBLEServer* server = NimBLEDevice::getServer();
  if (!server || server->getConnectedCount() == 0) return false;
  NimBLEAddress a = server->getPeerInfo(0).getAddress();
  strlcpy(addr, a.toString().c_str(), 18);
  for (char* p = addr; *p; p++) *p = toupper(*p);
  randomAddress = a.getType() != BLE_ADDR_PUBLIC;
  return true;
}

void releaseAll() { releaseEverything(); }

void update(uint32_t pressed, uint32_t previous, bool holdMode, uint32_t now) {
  if (!linkReady()) return;

  uint32_t rising = pressed & ~previous;
  uint32_t falling = previous & ~pressed;

  for (size_t i = 0; i < buttons::COUNT; i++) {
    uint32_t bit = 1u << i;
    if (falling & bit) {
      for (Slot& s : slots) {
        if (!s.code || s.tap || !(s.owners & bit)) continue;
        s.owners &= ~bit;
        if (!s.owners) release(s);
      }
    }
    if (!(rising & bit)) continue;
    uint8_t code = keymap::keyCode(store::key(i));
    if (!code) continue;
    Slot* s = find(code);
    if (!s) {
      s = find(0);
      if (!s) continue;                   // six keys are already down
      s->code = code;
      keyboard.press(code);
    }
    s->owners |= bit;
    s->tap = !holdMode;
    s->releaseAt = now + TAP_MS;
  }
}

void tick(uint32_t now) {
  if (!linkReady()) return;
  for (Slot& s : slots) {
    if (s.code && s.tap && (int32_t)(now - s.releaseAt) >= 0) release(s);
  }
}

void forgetPeers() {
  releaseAll();
  if (NimBLEServer* server = NimBLEDevice::getServer()) {
    for (uint16_t handle : server->getPeerDevices()) server->disconnect(handle);
  }
  NimBLEDevice::deleteAllBonds();
  Serial.println("[hid] pairings deleted");
}

}  // namespace hidkb
