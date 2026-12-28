#pragma once
// Model, language and version of a firmware, in one text that stays whole in the binary file:
//   @CoperniTherm:<model>:<language>:<version>@
// The web UI reads it in the file chosen for an update and refuses the one of another model: two boards with the
// same chip (ESP32-S3-Zero and AtomS3 Lite) would accept each other's firmware, and start with the wrong pins.

#include <cstring>
#include <string>

namespace tstat {

// not inlined: otherwise the compiler could copy only the pieces it needs, and the text would not be in the file
__attribute__((noinline)) inline std::string firmware_model(const char *mark) {
  const char *a = strchr(mark, ':');
  const char *b = a != nullptr ? strchr(a + 1, ':') : nullptr;
  return b != nullptr ? std::string(a + 1, b) : std::string();
}

}  // namespace tstat
