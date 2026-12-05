// Tests for the hardware-independent parts. They run on a PC: test/run.sh
#include <cstdio>
#include <cstring>
#include <vector>

#include "../RideToWooshHID/src/input/buttons.h"
#include "../RideToWooshHID/src/input/ride_protocol.h"
#include "../RideToWooshHID/src/output/keymap.h"
#include "../RideToWooshHID/src/update/version.h"
#include "../RideToWooshHID/src/util/utf8.h"

static int failures = 0;
#define CHECK(cond) \
  do { if (!(cond)) { printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

typedef std::vector<uint8_t> Bytes;

static void varint(Bytes& out, uint64_t v) {
  while (v >= 0x80) { out.push_back((uint8_t)(v | 0x80)); v >>= 7; }
  out.push_back((uint8_t)v);
}

// A keypad message with the given raw button map (0 bit = pressed).
static Bytes keypad(uint32_t raw) {
  Bytes m = {ride::MSG_KEYPAD, 0x08};
  varint(m, raw);
  return m;
}

static void addLever(Bytes& m, int id, int value) {
  Bytes inner = {0x08, (uint8_t)id, 0x10};
  varint(inner, ((uint32_t)value << 1) ^ (uint32_t)(value >> 31));   // zig-zag
  m.push_back(0x1A);
  varint(m, inner.size());
  m.insert(m.end(), inner.begin(), inner.end());
}

static uint32_t bit(const char* id) { return 1u << buttons::indexOf(id); }

static void testProtocol() {
  uint32_t pressed = 123;
  Bytes none = keypad(0xFFFFFFFF);
  CHECK(ride::decodeKeypad(none.data(), none.size(), pressed) && pressed == 0);

  Bytes a = keypad(0xFFFFFFFF & ~0x10u);
  CHECK(ride::decodeKeypad(a.data(), a.size(), pressed) && pressed == bit("A_BTN"));

  Bytes two = keypad(0xFFFFFFFF & ~(0x100u | 0x2000u));
  CHECK(ride::decodeKeypad(two.data(), two.size(), pressed));
  CHECK(pressed == (bit("SHFT_UP_L_BTN") | bit("SHFT_DN_R_BTN")));

  Bytes unusedBit = keypad(0xFFFFFFFF & ~0x800u);             // bit 11 is no button
  CHECK(ride::decodeKeypad(unusedBit.data(), unusedBit.size(), pressed) && pressed == 0);

  Bytes levers = keypad(0xFFFFFFFF);
  addLever(levers, 0, -100);
  addLever(levers, 1, 55);
  CHECK(ride::decodeKeypad(levers.data(), levers.size(), pressed));
  CHECK(pressed == (bit("STEER_LL_BTN") | bit("STEER_RR_BTN")));

  Bytes slight = keypad(0xFFFFFFFF);
  addLever(slight, 0, ride::LEVER_THRESHOLD - 1);
  addLever(slight, 1, -(ride::LEVER_THRESHOLD - 1));
  CHECK(ride::decodeKeypad(slight.data(), slight.size(), pressed) && pressed == 0);

  // An unknown field before the button map is skipped.
  Bytes extra = {ride::MSG_KEYPAD, 0x12, 0x02, 0xAA, 0xBB, 0x08};
  varint(extra, 0xFFFFFFFF & ~0x1u);
  CHECK(ride::decodeKeypad(extra.data(), extra.size(), pressed) && pressed == bit("LEFT_BTN"));

  // Broken input must be rejected without reading past the end.
  const uint8_t other[] = {0x15, 0x08, 0x00};
  const uint8_t cutVarint[] = {ride::MSG_KEYPAD, 0x08, 0xFF};
  const uint8_t badLength[] = {ride::MSG_KEYPAD, 0x1A, 0x7F, 0x08};
  const uint8_t noMap[] = {ride::MSG_KEYPAD, 0x10, 0x01};
  CHECK(!ride::decodeKeypad(other, sizeof other, pressed));
  CHECK(!ride::decodeKeypad(cutVarint, sizeof cutVarint, pressed));
  CHECK(!ride::decodeKeypad(badLength, sizeof badLength, pressed));
  CHECK(!ride::decodeKeypad(noMap, sizeof noMap, pressed));
  CHECK(!ride::decodeKeypad(nullptr, 0, pressed));
  CHECK(!ride::decodeKeypad(a.data(), 1, pressed));

  // Every truncation of a valid message is handled.
  for (size_t n = 0; n < levers.size(); n++) ride::decodeKeypad(levers.data(), n, pressed);

  const uint8_t battery[] = {ride::MSG_BATTERY, 0x10, 82};
  const uint8_t badBattery[] = {ride::MSG_BATTERY, 0x10, 0xC8, 0x01};   // 200
  const uint8_t noLevel[] = {ride::MSG_BATTERY, 0x12, 0x00};            // not a varint field
  CHECK(ride::decodeBattery(battery, sizeof battery) == 82);
  CHECK(ride::decodeBattery(badBattery, sizeof badBattery) == -1);
  CHECK(ride::decodeBattery(noLevel, sizeof noLevel) == -1);
  CHECK(ride::decodeBattery(battery, 2) == -1);
  CHECK(ride::decodeBattery(a.data(), a.size()) == -1);
}

static void testButtons() {
  CHECK(buttons::indexOf("LEFT_BTN") == 0);
  CHECK(buttons::indexOf("STEER_LL_BTN") == buttons::LEVER_LEFT_L);
  CHECK(buttons::indexOf("STEER_RR_BTN") == buttons::LEVER_RIGHT_R);
  CHECK(buttons::indexOf("NOPE") == -1 && buttons::indexOf(nullptr) == -1);
  for (size_t i = 0; i < buttons::COUNT; i++) {
    CHECK(strlen(buttons::TABLE[i].id) <= 15);                // limit for storage keys
    CHECK(buttons::indexOf(buttons::TABLE[i].id) == (int)i);
  }
}

static bool norm(const char* in, const char* expected) {
  char out[keymap::TOKEN_MAX];
  return keymap::normalize(in, out) && strcmp(out, expected) == 0;
}

static void testKeymap() {
  char out[keymap::TOKEN_MAX];
  CHECK(norm("", "") && norm("k", "k") && norm("K", "k") && norm("7", "7") && norm("\"", "\"") && norm("\\", "\\"));
  CHECK(norm("up", "UP") && norm("SPACE", "SPACE") && norm("f5", "F5") && norm("F12", "F12"));
  CHECK(!keymap::normalize("F13", out) && !keymap::normalize("F0", out) && !keymap::normalize("F1x", out));
  CHECK(!keymap::normalize("ab", out) && !keymap::normalize(" ", out) && !keymap::normalize("\x7f", out));
  CHECK(!keymap::normalize("\xc3\xa4", out));                 // "ä" is not ASCII
  CHECK(!keymap::normalize("TOOLONGNAME", out) && !keymap::normalize(nullptr, out));

  CHECK(keymap::keyCode("") == 0 && keymap::keyCode("nonsense") == 0);
  CHECK(keymap::keyCode("i") == 'i' && keymap::keyCode("I") == 'i' && keymap::keyCode("SPACE") == ' ');
  CHECK(keymap::keyCode("UP") == 0xDA && keymap::keyCode("ENTER") == 0xB0);
  CHECK(keymap::keyCode("F1") == 0xC2 && keymap::keyCode("F12") == 0xCD);
}

static void testVersion() {
  CHECK(version::isNewer("v2.0.1", "2.0.0") && version::isNewer("2.1.0", "2.0.9") && version::isNewer("v10.0.0", "9.9.9"));
  CHECK(version::isNewer("2.1", "2.0.5"));
  CHECK(!version::isNewer("2.0.0", "2.0.0") && !version::isNewer("v1.9.9", "2.0.0"));
  CHECK(!version::isNewer("latest", "2.0.0") && !version::isNewer("", "2.0.0") && !version::isNewer(nullptr, "2.0.0"));
}

static void testUtf8() {
  CHECK(utf8::valid("") && utf8::valid("Heimnetz") && utf8::valid("Gr\xc3\xbc\xc3\x9f" "e \xe2\x80\x9e\xf0\x9f\x9a\xb2"));
  CHECK(!utf8::valid("ab\xc3") && !utf8::valid("\xff") && !utf8::valid("a\x80" "b") && !utf8::valid(nullptr));
  CHECK(!utf8::valid("\xc0\xaf") && !utf8::valid("\xed\xa0\x80"));      // overlong, surrogate
  char cut[] = "Men\xc3\xbc\xe2\x80";                                    // ends inside a character
  utf8::trim(cut);
  CHECK(strcmp(cut, "Men\xc3\xbc") == 0);
}

int main() {
  testUtf8();
  testProtocol();
  testButtons();
  testKeymap();
  testVersion();
  if (failures) { printf("%d check(s) failed\n", failures); return 1; }
  printf("all tests passed\n");
  return 0;
}
