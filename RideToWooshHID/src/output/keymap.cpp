#include "keymap.h"

#include <stdio.h>
#include <string.h>

namespace keymap {
namespace {

struct Named { const char* name; uint8_t code; };

const Named NAMED[] = {
  {"UP", 0xDA},   {"DOWN", 0xD9}, {"LEFT", 0xD8}, {"RIGHT", 0xD7},
  {"SPACE", ' '}, {"ENTER", 0xB0}, {"ESC", 0xB1}, {"TAB", 0xB3},
  {"BKSP", 0xB2}, {"PGUP", 0xD3}, {"PGDN", 0xD6},
};
constexpr uint8_t KEY_F1 = 0xC2;

char upper(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 32) : c; }
char lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

}  // namespace

bool normalize(const char* in, char out[TOKEN_MAX]) {
  out[0] = 0;
  if (!in) return false;
  size_t n = strlen(in);
  if (n == 0) return true;
  if (n >= TOKEN_MAX) return false;

  if (n == 1) {
    char c = lower(in[0]);
    if (c < 0x21 || c > 0x7E) return false;   // printable ASCII, no space
    out[0] = c;
    out[1] = 0;
    return true;
  }

  char name[TOKEN_MAX];
  for (size_t i = 0; i <= n; i++) name[i] = upper(in[i]);

  for (const Named& k : NAMED) {
    if (strcmp(name, k.name) == 0) { strcpy(out, name); return true; }
  }
  int f = 0;
  char tail = 0;
  if (sscanf(name, "F%d%c", &f, &tail) == 1 && f >= 1 && f <= 12) {
    snprintf(out, TOKEN_MAX, "F%d", f);
    return true;
  }
  return false;
}

uint8_t keyCode(const char* token) {
  char t[TOKEN_MAX];
  if (!normalize(token, t) || !t[0]) return 0;
  if (!t[1]) return (uint8_t)t[0];
  for (const Named& k : NAMED) {
    if (strcmp(t, k.name) == 0) return k.code;
  }
  int f = 0;
  if (sscanf(t, "F%d", &f) == 1) return (uint8_t)(KEY_F1 + f - 1);
  return 0;
}

}  // namespace keymap
