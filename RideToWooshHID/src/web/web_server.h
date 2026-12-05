// Web server: the single-page UI, the live WebSocket (/ws), GET /status and
// the manual firmware upload (POST /update).
#pragma once
#include <Arduino.h>

namespace web {

void begin();
void tick(uint32_t now);

size_t clients();                                   // connected browsers
void broadcast(const String& json);
void sendTo(uint32_t client, const String& json);

// What GET /status returns (set by the main loop, read by the server task).
void setStatus(const String& json);

}  // namespace web
