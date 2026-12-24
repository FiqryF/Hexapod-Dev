#pragma once

#include <stdint.h>

namespace diagnostics {

constexpr unsigned long serialBaud = 115200;
constexpr unsigned long reportIntervalMs = 5000;
constexpr uint32_t expectedFlashBytes = 16u * 1024u * 1024u;
constexpr uint32_t expectedPsramBytes = 8u * 1024u * 1024u;

}  // namespace diagnostics
