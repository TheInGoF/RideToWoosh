#include "web_server.h"

#include <ESPAsyncWebServer.h>
#include <WiFi.h>

#include "../config.h"
#include "../update/updater.h"
#include "web_assets.h"
#include "ws_messages.h"

namespace web {
namespace {

AsyncWebServer    server(80);
AsyncWebSocket    socket("/ws");
SemaphoreHandle_t statusLock = nullptr;
String            statusJson = "{}";
uint32_t          lastCleanup = 0;

// A page from another site must not be able to talk to the stick through the
// user's browser: requests that change something must come from our own page.
bool sameOrigin(AsyncWebServerRequest* request) {
  if (!request->hasHeader("Origin")) return true;        // not a browser
  String origin = request->header("Origin");
  int slashes = origin.indexOf("//");
  return slashes >= 0 && origin.substring(slashes + 2).equalsIgnoreCase(request->host());
}

void onSocketEvent(AsyncWebSocket*, AsyncWebSocketClient* client, AwsEventType type,
                   void* arg, uint8_t* data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    wsmsg::onConnect(client->id());
  } else if (type == WS_EVT_DATA) {
    AwsFrameInfo* info = (AwsFrameInfo*)arg;
    bool wholeText = info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT;
    if (wholeText) wsmsg::onMessage(client->id(), data, len);
  }
}

void sendIndex(AsyncWebServerRequest* request) {
  AsyncWebServerResponse* response =
      request->beginResponse(200, "text/html; charset=utf-8", INDEX_HTML_GZ, INDEX_HTML_GZ_LEN);
  response->addHeader("Content-Encoding", "gzip");
  response->addHeader("Cache-Control", "no-cache");
  request->send(response);
}

// Captive portal: phones probe some internet address after joining the
// access point. Sending them to our page makes the setup open by itself.
void onNotFound(AsyncWebServerRequest* request) {
  bool viaAp = ON_AP_FILTER(request);
  String host = request->host();
  if (viaAp && host != WiFi.softAPIP().toString() && !host.startsWith(HOSTNAME)) {
    request->redirect("http://" + WiFi.softAPIP().toString() + "/");
    return;
  }
  request->send(404, "text/plain", "Not found");
}

// Manual firmware upload. One upload at a time: `uploader` is the request
// that owns it; pieces of any other request are ignored. All of this runs in
// the web server task.
AsyncWebServerRequest* uploader = nullptr;

void onUploadDone(AsyncWebServerRequest* request) {
  bool ok = request->_tempObject != nullptr;       // set when the upload was accepted
  request->send(ok ? 200 : 400, "text/plain", ok ? "OK" : "Update failed");
}

// Receives the firmware file piece by piece.
void onUploadData(AsyncWebServerRequest* request, const String&, size_t index,
                  uint8_t* data, size_t len, bool final) {
  if (index == 0 && !uploader && sameOrigin(request) &&
      request->hasHeader("X-Requested-With") && updater::uploadBegin()) {
    uploader = request;
    // A browser that goes away mid-upload must not block later updates.
    request->onDisconnect([request]() {
      if (uploader != request) return;
      updater::uploadAbort();
      uploader = nullptr;
    });
  }
  if (request != uploader) return;
  if (len && !updater::uploadWrite(data, len)) {
    updater::uploadAbort();
    uploader = nullptr;
    return;
  }
  if (final) {
    uploader = nullptr;
    // The server frees _tempObject with the request; here it is only a mark.
    if (updater::uploadEnd()) request->_tempObject = malloc(1);
  }
}

}  // namespace

void begin() {
  statusLock = xSemaphoreCreateMutex();

  server.on("/", HTTP_GET, sendIndex);
  server.on("/status", HTTP_GET, [](AsyncWebServerRequest* request) {
    xSemaphoreTake(statusLock, portMAX_DELAY);
    String copy = statusJson;
    xSemaphoreGive(statusLock);
    request->send(200, "application/json", copy);
  });
  server.on("/update", HTTP_POST, onUploadDone, onUploadData);
  server.onNotFound(onNotFound);

  socket.handleHandshake(sameOrigin);
  socket.onEvent(onSocketEvent);
  server.addHandler(&socket);
  server.begin();
}

void tick(uint32_t now) {
  if (now - lastCleanup < 1000) return;
  lastCleanup = now;
  socket.cleanupClients();
}

size_t clients() { return socket.count(); }

void broadcast(const String& json) {
  if (socket.count()) socket.textAll(json);
}

void sendTo(uint32_t client, const String& json) {
  if (socket.hasClient(client)) socket.text(client, json);
}

void setStatus(const String& json) {
  xSemaphoreTake(statusLock, portMAX_DELAY);
  statusJson = json;
  xSemaphoreGive(statusLock);
}

}  // namespace web
