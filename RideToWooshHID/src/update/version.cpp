#include "version.h"

#include <stdio.h>

namespace version {

bool parse(const char* text, int out[3]) {
  out[0] = out[1] = out[2] = 0;
  if (!text) return false;
  if (*text == 'v' || *text == 'V') text++;
  return sscanf(text, "%d.%d.%d", &out[0], &out[1], &out[2]) >= 1 &&
         out[0] >= 0 && out[1] >= 0 && out[2] >= 0;
}

bool isNewer(const char* candidate, const char* current) {
  int a[3], b[3];
  if (!parse(candidate, a) || !parse(current, b)) return false;
  for (int i = 0; i < 3; i++) {
    if (a[i] != b[i]) return a[i] > b[i];
  }
  return false;
}

}  // namespace version
