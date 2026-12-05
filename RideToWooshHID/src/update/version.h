// Version numbers of the form "2.1.0" or "v2.1.0". Plain C++ (tested on a PC).
#pragma once

namespace version {

// Reads "v1.2.3" / "1.2.3"; missing parts count as 0. False if it is no version.
bool parse(const char* text, int out[3]);

// True if `candidate` is a valid version and newer than `current`.
bool isNewer(const char* candidate, const char* current);

}  // namespace version
