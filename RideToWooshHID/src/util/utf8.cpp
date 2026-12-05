#include "utf8.h"

#include <stdint.h>

namespace utf8 {

size_t validPrefix(const char* text) {
  if (!text) return 0;
  const uint8_t* s = (const uint8_t*)text;
  size_t i = 0;
  while (s[i]) {
    uint8_t lead = s[i];
    size_t len = lead < 0x80 ? 1 : (lead >> 5) == 0x06 ? 2 : (lead >> 4) == 0x0E ? 3 : (lead >> 3) == 0x1E ? 4 : 0;
    if (!len) break;
    uint32_t code = len == 1 ? lead : lead & (0xFF >> (len + 1));
    size_t k = 1;
    for (; k < len && (s[i + k] & 0xC0) == 0x80; k++) code = (code << 6) | (s[i + k] & 0x3F);
    if (k < len) break;                                   // cut off or broken
    static const uint32_t MIN[] = {0, 0, 0x80, 0x800, 0x10000};
    if (code < MIN[len] || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) break;
    i += len;
  }
  return i;
}

void trim(char* text) {
  if (text) text[validPrefix(text)] = 0;
}

}  // namespace utf8
