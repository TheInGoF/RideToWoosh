#include "buttons.h"

#include <string.h>

namespace buttons {

// Bit positions found on a real Zwift Ride (bit 11 is unused).
const Def TABLE[COUNT] = {
  {"LEFT_BTN",      0x0001},  // d-pad
  {"UP_BTN",        0x0002},
  {"RIGHT_BTN",     0x0004},
  {"DOWN_BTN",      0x0008},
  {"A_BTN",         0x0010},
  {"B_BTN",         0x0020},
  {"Y_BTN",         0x0040},
  {"Z_BTN",         0x0080},
  {"SHFT_UP_L_BTN", 0x0100},  // left shifter
  {"SHFT_DN_L_BTN", 0x0200},
  {"AUX_L_BTN",     0x0400},  // extra button at the left brake
  {"SHFT_UP_R_BTN", 0x1000},  // right shifter
  {"SHFT_DN_R_BTN", 0x2000},
  {"AUX_R_BTN",     0x4000},  // extra button at the right brake
  {"STEER_LL_BTN",  0},       // left lever pushed left
  {"STEER_LR_BTN",  0},       // left lever pushed right
  {"STEER_RL_BTN",  0},       // right lever pushed left
  {"STEER_RR_BTN",  0},       // right lever pushed right
};

int indexOf(const char* id) {
  if (!id) return -1;
  for (size_t i = 0; i < COUNT; i++) {
    if (strcmp(id, TABLE[i].id) == 0) return (int)i;
  }
  return -1;
}

}  // namespace buttons
