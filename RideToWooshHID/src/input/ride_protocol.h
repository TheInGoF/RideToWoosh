// Decoder for the messages the Zwift Ride sends. Plain C++ without any
// hardware dependency, so it is also built and tested on a PC (see test/).
//
// A notification is one type byte followed by a protobuf message:
//   0x23 keypad status   field 1 (varint)  button map, a pressed button is a 0 bit
//                        field 3 (nested)  analog lever {1: id, 2: sint value -100..100}
//   0x19 battery level   first varint field, percent
// The button layout follows the public reverse engineering by MAKINOLO.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace ride {

constexpr uint8_t MSG_KEYPAD  = 0x23;
constexpr uint8_t MSG_BATTERY = 0x19;

// Lever deflection (of 100) from which a lever direction counts as pressed.
constexpr int LEVER_THRESHOLD = 40;

// Decodes a keypad message into a mask of pressed buttons (bit n = button n
// of buttons::TABLE). Returns false if the data is not a keypad message.
bool decodeKeypad(const uint8_t* data, size_t len, uint32_t& pressed);

// Battery percent from a battery message, or -1.
int decodeBattery(const uint8_t* data, size_t len);

}  // namespace ride
