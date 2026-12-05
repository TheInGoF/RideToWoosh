#include "ride_protocol.h"

#include "buttons.h"

namespace ride {
namespace {

// Bounds-checked protobuf reader.
struct Reader {
  const uint8_t* p;
  const uint8_t* end;

  size_t left() const { return (size_t)(end - p); }

  bool varint(uint64_t& v) {
    v = 0;
    for (int shift = 0; shift < 64 && p < end; shift += 7) {
      uint8_t b = *p++;
      v |= (uint64_t)(b & 0x7F) << shift;
      if (!(b & 0x80)) return true;
    }
    return false;
  }

  // Reads the length of a nested field and returns a reader for its content.
  bool nested(Reader& out) {
    uint64_t n;
    if (!varint(n) || n > left()) return false;
    out = Reader{p, p + n};
    p += n;
    return true;
  }

  bool skip(uint8_t wire) {
    uint64_t v;
    Reader ignored{nullptr, nullptr};
    switch (wire) {
      case 0: return varint(v);
      case 1: if (left() < 8) return false; p += 8; return true;
      case 2: return nested(ignored);
      case 5: if (left() < 4) return false; p += 4; return true;
      default: return false;
    }
  }
};

// One analog lever entry: {1: id (0 left, 1 right), 2: zig-zag value}.
void readLever(Reader r, int lever[2]) {
  int id = -1;
  bool haveValue = false;
  uint64_t value = 0;
  while (r.p < r.end) {
    uint64_t tag, v;
    if (!r.varint(tag)) return;
    uint8_t wire = tag & 7;
    if (wire == 0) {
      if (!r.varint(v)) return;
      if ((tag >> 3) == 1) id = (int)v;
      else if ((tag >> 3) == 2) { value = v; haveValue = true; }
    } else if (!r.skip(wire)) {
      return;
    }
  }
  if ((id == 0 || id == 1) && haveValue) {
    uint32_t z = (uint32_t)value;
    lever[id] = (int32_t)(z >> 1) ^ -(int32_t)(z & 1);
  }
}

}  // namespace

bool decodeKeypad(const uint8_t* data, size_t len, uint32_t& pressed) {
  if (!data || len < 2 || data[0] != MSG_KEYPAD) return false;

  Reader r{data + 1, data + len};
  bool haveMap = false;
  uint32_t raw = 0;
  int lever[2] = {0, 0};

  while (r.p < r.end) {
    uint64_t tag, v;
    if (!r.varint(tag)) break;
    uint32_t field = (uint32_t)(tag >> 3);
    uint8_t wire = tag & 7;
    if (field == 1 && wire == 0) {
      if (!r.varint(v)) break;
      raw = (uint32_t)v;
      haveMap = true;
    } else if (field == 3 && wire == 2) {
      Reader inner{nullptr, nullptr};
      if (!r.nested(inner)) break;
      readLever(inner, lever);
    } else if (!r.skip(wire)) {
      break;
    }
  }
  if (!haveMap) return false;

  uint32_t mask = 0;
  for (size_t i = 0; i < buttons::COUNT; i++) {
    uint32_t bit = buttons::TABLE[i].rawMask;
    if (bit && !(raw & bit)) mask |= 1u << i;   // the Ride reports pressed as 0
  }
  if (lever[0] <= -LEVER_THRESHOLD) mask |= 1u << buttons::LEVER_LEFT_L;
  if (lever[0] >=  LEVER_THRESHOLD) mask |= 1u << buttons::LEVER_LEFT_R;
  if (lever[1] <= -LEVER_THRESHOLD) mask |= 1u << buttons::LEVER_RIGHT_L;
  if (lever[1] >=  LEVER_THRESHOLD) mask |= 1u << buttons::LEVER_RIGHT_R;
  pressed = mask;
  return true;
}

int decodeBattery(const uint8_t* data, size_t len) {
  if (!data || len < 3 || data[0] != MSG_BATTERY) return -1;
  // The level is the first varint field of the message.
  Reader r{data + 1, data + len};
  uint64_t tag, level;
  if (!r.varint(tag) || (tag & 7) != 0 || !r.varint(level) || level > 100) return -1;
  return (int)level;
}

}  // namespace ride
