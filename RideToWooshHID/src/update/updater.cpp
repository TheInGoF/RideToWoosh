#include "updater.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Update.h>
#include <WiFiClientSecure.h>
#include <atomic>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>

#include "../config.h"
#include "ca_roots.h"
#include "version.h"

// The Arduino core asks this at start-up. Returning true keeps a freshly
// updated firmware "on probation": it is confirmed in tick() once it has run
// for a while. If it crashes before that, the bootloader returns to the
// previous firmware.
extern "C" bool verifyRollbackLater() { return true; }

namespace updater {
namespace {

constexpr uint32_t CONFIRM_AFTER_MS = 30000;
constexpr uint32_t CHECK_MIN_GAP_MS = 10UL * 60 * 1000;
constexpr uint32_t AUTO_FIRST_CHECK_MS = 60000;            // after start-up
constexpr uint32_t AUTO_CHECK_EVERY_MS = 24UL * 3600 * 1000;
constexpr uint32_t STALL_TIMEOUT_MS = 20000;
constexpr size_t   API_REPLY_MAX = 16384;
constexpr uint32_t TLS_MIN_HEAP = 60000;

constexpr uint32_t CMD_CHECK = 1, CMD_INSTALL = 2;

TaskHandle_t      taskHandle = nullptr;
SemaphoreHandle_t lock = nullptr;
Status            shared;                    // guarded by lock
std::atomic<State> current{State::Idle};   // copy of shared.state for cheap reads
std::atomic<bool> changed{true};
std::atomic<bool> flashBusy{false};          // download or upload owns the flash
std::atomic<uint32_t> lastCheck{0};          // millis() of the last check, 0 = never
bool              confirmed = false;
uint32_t          lastAutoCheck = 0;

// Download details of the newest release. Only the updater task touches them.
String assetUrl;
String assetSha256;                          // lower-case hex, may be empty
size_t assetSize = 0;

template <typename F> void edit(F change) {
  xSemaphoreTake(lock, portMAX_DELAY);
  change(shared);
  xSemaphoreGive(lock);
  changed = true;
}

void setState(State s, const char* error = "") {
  current = s;
  edit([&](Status& st) {
    st.state = s;
    strlcpy(st.error, error, sizeof st.error);
    if (s != State::Downloading) st.percent = 0;
  });
  if (s == State::Error) Serial.printf("[update] error: %s\n", error);
}

// Collects a reply up to a size limit; what is beyond the limit is dropped.
class CappedBuffer : public Stream {
 public:
  String data;
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t* buf, size_t len) override {
    size_t room = API_REPLY_MAX > data.length() ? API_REPLY_MAX - data.length() : 0;
    data.concat((const char*)buf, len < room ? len : room);
    return len;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
};

bool prepareTls(WiFiClientSecure& client) {
  if (ESP.getFreeHeap() < TLS_MIN_HEAP) return false;
  client.setCACert(CA_ROOTS_PEM);
  return true;
}

void configure(HTTPClient& http) {
  http.setUserAgent("RideToWooshHID/" FW_VERSION);
  http.setConnectTimeout(10000);
  http.setTimeout(10000);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
}

void check() {
  setState(State::Checking);
  lastCheck = millis() ? millis() : 1;
  WiFiClientSecure client;
  if (!prepareTls(client)) return setState(State::Error, "memory");

  HTTPClient http;
  configure(http);
  if (!http.begin(client, "https://api.github.com/repos/" UPDATE_REPO "/releases/latest")) {
    return setState(State::Error, "connect");
  }
  http.addHeader("Accept", "application/vnd.github+json");
  int code = http.GET();
  CappedBuffer body;
  body.data.reserve(API_REPLY_MAX);
  if (code == HTTP_CODE_OK) http.writeToStream(&body);
  http.end();

  if (code == HTTP_CODE_NOT_FOUND) return setState(State::UpToDate);   // no release yet
  if (code < 0) return setState(State::Error, "connect");
  if (code != HTTP_CODE_OK) return setState(State::Error, "http");

  // The release notes ("body") come last in the reply, so a reply that was
  // cut off at the size limit still contains the version and the files.
  JsonDocument filter;
  filter["tag_name"] = true;
  filter["body"] = true;
  filter["assets"][0]["name"] = true;
  filter["assets"][0]["size"] = true;
  filter["assets"][0]["digest"] = true;
  filter["assets"][0]["browser_download_url"] = true;
  JsonDocument doc;
  deserializeJson(doc, body.data, DeserializationOption::Filter(filter));
  const char* tag = doc["tag_name"] | "";
  int parsed[3];
  if (!version::parse(tag, parsed)) return setState(State::Error, "parse");

  assetUrl = "";
  assetSha256 = "";
  assetSize = 0;
  for (JsonObject asset : doc["assets"].as<JsonArray>()) {
    if (strcmp(asset["name"] | "", UPDATE_ASSET) != 0) continue;
    assetUrl = asset["browser_download_url"] | "";
    assetSize = asset["size"] | 0;
    String digest = asset["digest"] | "";
    if (digest.startsWith("sha256:")) assetSha256 = digest.substring(7);
    assetSha256.toLowerCase();
  }

  bool newer = version::isNewer(tag, FW_VERSION);
  edit([&](Status& st) {
    strlcpy(st.latest, tag[0] == 'v' ? tag + 1 : tag, sizeof st.latest);
    strlcpy(st.notes, doc["body"] | "", sizeof st.notes);
  });
  if (newer && !assetUrl.startsWith("https://")) return setState(State::Error, "no_asset");
  setState(newer ? State::Available : State::UpToDate);
  Serial.printf("[update] latest release %s, running %s\n", tag, FW_VERSION);
}

// Opens the download, following redirects by hand (GitHub hands the file
// over to a storage server). Returns the HTTP status of the last request.
int openDownload(HTTPClient& http, WiFiClientSecure& client, String url) {
  static const char* wanted[] = {"Location"};
  for (int hop = 0; hop < 5; hop++) {
    if (!url.startsWith("https://") || !http.begin(client, url)) return -1;
    http.collectHeaders(wanted, 1);
    int code = http.GET();
    if (code != 301 && code != 302 && code != 303 && code != 307 && code != 308) return code;
    url = http.header("Location");
    http.end();
  }
  return -1;
}

String hex(const uint8_t* bytes, size_t len) {
  String out;
  char pair[3];
  for (size_t i = 0; i < len; i++) {
    snprintf(pair, sizeof pair, "%02x", bytes[i]);
    out += pair;
  }
  return out;
}

// Streams the firmware into the unused slot. Returns an error code or nullptr.
const char* download(HTTPClient& http, uint8_t* buf, size_t bufSize) {
  int total = http.getSize();
  if (total <= 0 || (assetSize && (size_t)total != assetSize)) return "size";
  if (!Update.begin(total, U_FLASH)) return "space";

  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);

  WiFiClient* stream = http.getStreamPtr();
  size_t done = 0;
  uint32_t lastData = millis();
  uint8_t shownPercent = 0;
  const char* error = nullptr;

  while (done < (size_t)total && !error) {
    size_t avail = stream->available();
    if (!avail) {
      if (!stream->connected() || millis() - lastData > STALL_TIMEOUT_MS) error = "download";
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }
    size_t want = total - done;
    if (want > bufSize) want = bufSize;
    if (want > avail) want = avail;
    size_t n = stream->readBytes(buf, want);
    if (!n) continue;
    lastData = millis();
    mbedtls_sha256_update(&sha, buf, n);
    if (Update.write(buf, n) != n) { error = "flash"; break; }
    done += n;
    uint8_t percent = (uint8_t)((uint64_t)done * 100 / total);
    if (percent != shownPercent) {
      shownPercent = percent;
      edit([&](Status& st) { st.percent = percent; });
    }
    vTaskDelay(1);                              // let the other tasks run
  }

  uint8_t digest[32];
  mbedtls_sha256_finish(&sha, digest);
  mbedtls_sha256_free(&sha);
  if (!error && assetSha256.length() && hex(digest, sizeof digest) != assetSha256) error = "hash";
  // end() checks the image itself and only then switches the boot slot.
  if (!error && !Update.end()) error = "flash";
  if (error) Update.abort();
  return error;
}

void install() {
  if (assetUrl.isEmpty()) return setState(State::Error, "no_asset");
  if (flashBusy.exchange(true)) return setState(State::Error, "busy");
  setState(State::Downloading);

  const char* error = nullptr;
  {
    WiFiClientSecure client;
    HTTPClient http;
    configure(http);
    uint8_t* buf = (uint8_t*)malloc(4096);
    if (!buf || !prepareTls(client)) {
      error = "memory";
    } else {
      int code = openDownload(http, client, assetUrl);
      error = code == HTTP_CODE_OK ? download(http, buf, 4096) : (code < 0 ? "connect" : "http");
    }
    http.end();
    free(buf);
  }
  flashBusy = false;
  if (error) return setState(State::Error, error);
  Serial.println("[update] installed, restarting");
  setState(State::Done);
}

void task(void*) {
  for (;;) {
    uint32_t cmd = 0;
    xTaskNotifyWait(0, UINT32_MAX, &cmd, portMAX_DELAY);
    if (cmd & CMD_CHECK) check();
    if (cmd & CMD_INSTALL) install();
  }
}

bool working(State s) {
  return s == State::Checking || s == State::Downloading || s == State::Done;
}

}  // namespace

void begin() {
  lock = xSemaphoreCreateMutex();
  xTaskCreate(task, "update", 12288, nullptr, 1, &taskHandle);
}

bool supported() { return esp_ota_get_next_update_partition(nullptr) != nullptr; }

Status status() {
  xSemaphoreTake(lock, portMAX_DELAY);
  Status copy = shared;
  xSemaphoreGive(lock);
  return copy;
}

bool takeChanged() { return changed.exchange(false); }

void requestCheck(bool force) {
  if (working(current) || flashBusy) return;
  uint32_t checkedAt = lastCheck;
  if (!force && checkedAt && millis() - checkedAt < CHECK_MIN_GAP_MS) return;
  xTaskNotify(taskHandle, CMD_CHECK, eSetBits);
}

void requestInstall() {
  if (current != State::Available) return;
  xTaskNotify(taskHandle, CMD_INSTALL, eSetBits);
}

void tick(uint32_t now, bool online, bool rideConnected, bool autoUpdate) {
  if (!confirmed && now > CONFIRM_AFTER_MS) {
    confirmed = true;
    esp_ota_mark_app_valid_cancel_rollback();   // this firmware works: keep it
  }
  if (!autoUpdate || !online || rideConnected) return;

  // Automatic mode: look once after start-up and then daily, and install
  // only while nobody is riding.
  bool due = lastAutoCheck ? now - lastAutoCheck > AUTO_CHECK_EVERY_MS : now > AUTO_FIRST_CHECK_MS;
  if (due) {
    lastAutoCheck = now ? now : 1;
    requestCheck(false);
  }
  if (current == State::Available) requestInstall();
}

bool uploadBegin() {
  if (working(current) || flashBusy.exchange(true)) return false;
  if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
    flashBusy = false;
    return false;
  }
  return true;
}

bool uploadWrite(const uint8_t* data, size_t len) {
  return Update.write(const_cast<uint8_t*>(data), len) == len;
}

bool uploadEnd() {
  bool ok = Update.end(true);
  flashBusy = false;
  if (ok) {
    edit([](Status& st) { st.manual = true; });
    setState(State::Done);
  }
  return ok;
}

void uploadAbort() {
  Update.abort();
  flashBusy = false;
}

}  // namespace updater
