#include "ride_link.h"

#include <NimBLEDevice.h>
#include <atomic>

#include "../app_events.h"
#include "ride_protocol.h"

namespace ridelink {
namespace {

// The Ride announces the short service FC82. Its characteristics share one
// base UUID with the other Zwift controllers.
const NimBLEUUID SVC_RIDE((uint16_t)0xFC82);
const NimBLEUUID SVC_ZWIFT("00000001-19ca-4651-86e5-fa29dcdd09d1");
const NimBLEUUID CHR_ASYNC("00000002-19ca-4651-86e5-fa29dcdd09d1");    // notify: buttons
const NimBLEUUID CHR_SYNC_RX("00000003-19ca-4651-86e5-fa29dcdd09d1");  // write: handshake
const char HANDSHAKE[] = "RideOn";

constexpr uint32_t SCAN_MS = 10000;          // one scan round; restarted in the task
constexpr uint32_t CONNECT_TIMEOUT_MS = 8000;
constexpr uint32_t RETRY_COOLDOWN_MS = 5000;   // after a failed connection attempt
constexpr uint32_t WRONG_COOLDOWN_MS = 60000;  // device that turned out not to be a Ride
constexpr size_t   COOLDOWNS = 4;

struct Candidate {
  NimBLEAddress addr;
  char name[32];
};

struct Cooldown {
  NimBLEAddress addr;
  uint32_t until = 0;
};

QueueHandle_t     candidates = nullptr;      // length 1: the device to connect to
SemaphoreHandle_t disconnected = nullptr;
portMUX_TYPE      cooldownLock = portMUX_INITIALIZER_UNLOCKED;
Cooldown          cooldowns[COOLDOWNS];
std::atomic<bool> busy{false};               // connecting or connected: ignore scan hits
std::atomic<bool> linkUp{false};
std::atomic<int>  batteryLevel{-1};
std::atomic<uint32_t> lastMask{0};
NimBLEClient*     client = nullptr;

bool coolingDown(const NimBLEAddress& addr) {
  uint32_t now = millis();
  bool hit = false;
  portENTER_CRITICAL(&cooldownLock);
  for (const Cooldown& c : cooldowns) {
    if (c.until && (int32_t)(c.until - now) > 0 && c.addr == addr) hit = true;
  }
  portEXIT_CRITICAL(&cooldownLock);
  return hit;
}

void addCooldown(const NimBLEAddress& addr, uint32_t ms) {
  static size_t next = 0;
  portENTER_CRITICAL(&cooldownLock);
  cooldowns[next].addr = addr;
  cooldowns[next].until = (millis() + ms) | 1;   // never 0, which means "free"
  next = (next + 1) % COOLDOWNS;
  portEXIT_CRITICAL(&cooldownLock);
}

// A Ride announces the FC82 service; older firmware is only recognisable by
// its name. Other Zwift devices (trainer, Click, Play) are left alone.
bool looksLikeRide(const NimBLEAdvertisedDevice* dev) {
  String name = dev->getName().c_str();
  if (name.indexOf("Zwift Ride") >= 0 || name.indexOf("Zwift SF2") >= 0) return true;
  if (!dev->isAdvertisingService(SVC_RIDE)) return false;
  return name.indexOf("Click") < 0 && name.indexOf("Play") < 0 &&
         name.indexOf("Hub") < 0 && name.indexOf("Cog") < 0;
}

class ScanCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* dev) override {
    if (busy.load() || !looksLikeRide(dev) || coolingDown(dev->getAddress())) return;
    Candidate c{dev->getAddress(), ""};
    strlcpy(c.name, dev->getName().c_str(), sizeof c.name);
    xQueueOverwrite(candidates, &c);
  }
};

// The queue keeps the order of quick presses; if it is ever full, the main
// loop still catches up through pressedMask().
void publish(uint32_t mask) {
  if (lastMask.exchange(mask) != mask) app::postButtons(mask);
}

class ClientCallbacks : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient*, int reason) override {
    Serial.printf("[ride] disconnected (reason %d)\n", reason);
    linkUp = false;
    batteryLevel = -1;
    publish(0);                    // no button may stay pressed
    xSemaphoreGive(disconnected);
  }
};

void onNotify(NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
  uint32_t mask;
  if (ride::decodeKeypad(data, len, mask)) {
    publish(mask);
    return;
  }
  int level = ride::decodeBattery(data, len);
  if (level >= 0) batteryLevel = level;
}

bool isStandardService(const NimBLEUUID& uuid) {
  return uuid.bitSize() == 16 && !(uuid == SVC_RIDE);
}

// Finds the notify and the write characteristic. Known UUIDs first; if a
// firmware variant uses others, take the first matching pair of a
// vendor-specific service.
bool findCharacteristics(NimBLERemoteCharacteristic*& notify, NimBLERemoteCharacteristic*& write) {
  notify = write = nullptr;
  NimBLERemoteCharacteristic* anyNotify = nullptr;
  NimBLERemoteCharacteristic* anyWrite = nullptr;

  for (NimBLERemoteService* svc : client->getServices(true)) {
    bool vendor = !isStandardService(svc->getUUID());
    for (NimBLERemoteCharacteristic* chr : svc->getCharacteristics(true)) {
      const NimBLEUUID uuid = chr->getUUID();
      if (uuid == CHR_ASYNC) notify = chr;
      if (uuid == CHR_SYNC_RX) write = chr;
      if (!vendor) continue;
      if (!anyNotify && (chr->canNotify() || chr->canIndicate())) anyNotify = chr;
      if (!anyWrite && (chr->canWrite() || chr->canWriteNoResponse())) anyWrite = chr;
    }
  }
  if (!notify || !write) {
    Serial.println("[ride] known characteristics not found, trying the first vendor pair");
    notify = anyNotify;
    write = anyWrite;
  }
  return notify && write;
}

enum class Result { Ok, Failed, NotARide };

Result connectTo(const Candidate& c) {
  Serial.printf("[ride] connecting to '%s' (%s)\n", c.name, c.addr.toString().c_str());
  if (!client->connect(c.addr, true)) {
    Serial.println("[ride] connect failed");
    return Result::Failed;
  }
  NimBLERemoteCharacteristic *notify, *write;
  if (!findCharacteristics(notify, write)) {
    Serial.println("[ride] no usable characteristics");
    return client->isConnected() ? Result::NotARide : Result::Failed;
  }
  // Subscribe first, then say hello: the Ride starts sending right after it.
  if (!notify->subscribe(notify->canNotify(), onNotify)) {
    Serial.println("[ride] subscribe failed");
    return Result::Failed;
  }
  if (!write->writeValue((const uint8_t*)HANDSHAKE, sizeof HANDSHAKE - 1,
                         !write->canWriteNoResponse())) {
    Serial.println("[ride] handshake failed");
    return Result::Failed;
  }
  return client->isConnected() ? Result::Ok : Result::Failed;
}

void reportUp(const Candidate& c) {
  app::Event e{};
  e.type = app::Ev::RideUp;
  strlcpy(e.ride.name, c.name[0] ? c.name : "Zwift Ride", sizeof e.ride.name);
  strlcpy(e.ride.addr, c.addr.toString().c_str(), sizeof e.ride.addr);
  for (char* p = e.ride.addr; *p; p++) *p = toupper(*p);
  app::post(e, 1000);
}

void task(void*) {
  NimBLEScan* scan = NimBLEDevice::getScan();
  for (;;) {
    // The scan runs in rounds, so a device that was skipped is seen again.
    if (!scan->isScanning()) scan->start(SCAN_MS, false, true);

    Candidate c;
    if (xQueueReceive(candidates, &c, pdMS_TO_TICKS(1000)) != pdTRUE) continue;

    busy = true;
    scan->stop();
    xSemaphoreTake(disconnected, 0);         // clear a stale signal
    linkUp = true;
    Result result = connectTo(c);
    if (result == Result::Ok) {
      Serial.println("[ride] ready, reading buttons");
      reportUp(c);
      while (client->isConnected()) xSemaphoreTake(disconnected, pdMS_TO_TICKS(1000));
      app::Event e{};
      e.type = app::Ev::RideDown;
      app::post(e, 1000);
    } else {
      // Wait until the link is really down, so its disconnect signal cannot
      // be mistaken for one of the next connection.
      if (client->isConnected()) {
        client->disconnect();
        xSemaphoreTake(disconnected, pdMS_TO_TICKS(3000));
      }
      addCooldown(c.addr, result == Result::NotARide ? WRONG_COOLDOWN_MS : RETRY_COOLDOWN_MS);
    }
    linkUp = false;
    xQueueReset(candidates);
    busy = false;
  }
}

}  // namespace

void begin() {
  candidates = xQueueCreate(1, sizeof(Candidate));
  disconnected = xSemaphoreCreateBinary();

  client = NimBLEDevice::createClient();
  static ClientCallbacks clientCallbacks;
  client->setClientCallbacks(&clientCallbacks, false);
  client->setConnectTimeout(CONNECT_TIMEOUT_MS);

  NimBLEScan* scan = NimBLEDevice::getScan();
  static ScanCallbacks scanCallbacks;
  scan->setScanCallbacks(&scanCallbacks, false);
  scan->setActiveScan(true);
  // Scan 30 ms of every 100 ms, so Wi-Fi keeps enough air time (units of 0.625 ms).
  scan->setInterval(160);
  scan->setWindow(48);

  xTaskCreate(task, "ride", 8192, nullptr, 2, nullptr);
  Serial.println("[ride] scanning for the Zwift Ride");
}

int battery() { return linkUp.load() ? batteryLevel.load() : -1; }

uint32_t pressedMask() { return lastMask.load(); }

}  // namespace ridelink
