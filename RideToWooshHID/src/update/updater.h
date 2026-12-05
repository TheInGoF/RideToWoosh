// Firmware update from the GitHub releases of the project.
//
// check:   asks GitHub for the latest release and compares the version
// install: downloads the firmware into the unused firmware slot, compares
//          size and SHA-256 with what GitHub announced, then switches slots.
// Anything that goes wrong before the switch leaves the running firmware
// untouched. A new firmware that does not start properly is rolled back by
// the bootloader on the next boot.
//
// Network and flash work run in their own task, so the main loop (and with it
// the keys) keeps running.
#pragma once
#include <Arduino.h>

namespace updater {

enum class State : uint8_t { Idle, Checking, UpToDate, Available, Downloading, Done, Error };

struct Status {
  State    state = State::Idle;
  char     latest[16] = "";      // version of the newest release
  char     notes[1200] = "";     // its release notes (may be cut off)
  char     error[24] = "";       // short error code for the web UI
  uint8_t  percent = 0;
  bool     manual = false;      // Done after a file upload, not a release
};

void begin();
void tick(uint32_t now, bool online, bool rideConnected, bool autoUpdate);

void requestCheck(bool force);   // not forced: at most once in ten minutes
void requestInstall();

Status status();
bool takeChanged();
bool supported();                // false if the flash layout has no second firmware slot

// Manual upload of a firmware file (web server task).
bool uploadBegin();
bool uploadWrite(const uint8_t* data, size_t len);
bool uploadEnd();
void uploadAbort();

}  // namespace updater
