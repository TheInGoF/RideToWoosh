// The buttons of the Zwift Ride handlebar. A button's position in TABLE is its
// index everywhere in the firmware; bit n of a "pressed" mask is button n.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace buttons {

constexpr size_t COUNT = 18;

struct Def {
  const char* id;       // stable name used in storage and by the web UI
  uint32_t    rawMask;  // bit in the Ride's button map, 0 for the analog levers
};

extern const Def TABLE[COUNT];

// The four lever directions are virtual buttons at the end of the table.
enum : uint8_t { LEVER_LEFT_L = 14, LEVER_LEFT_R, LEVER_RIGHT_L, LEVER_RIGHT_R };

// Index of the button with this id, or -1.
int indexOf(const char* id);

}  // namespace buttons
