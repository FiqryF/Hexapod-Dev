#pragma once

#include "diagnostics/hardware_tests.h"

namespace camera {

struct Reading {
    bench::Status status;
    bool enabled, streaming;
    unsigned width, height, pid, error;
    float fps;
    size_t jpegBytes;
};

bool start(bool vga);
void stop();
void probe();
void update();
Reading reading();

}  // namespace camera
