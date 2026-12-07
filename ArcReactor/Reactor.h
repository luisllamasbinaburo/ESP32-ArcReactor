// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <memory>

namespace arc {
class Reactor {
public:
    bool begin(uint16_t width, uint16_t height);
    bool render(uint16_t* pixels, size_t count, uint32_t nowMs);
    void surge(uint32_t nowMs);
    void setQuiet(bool quiet) { quiet_ = quiet; }
    bool quiet() const { return quiet_; }
private:
    struct Pixel {
        uint16_t metal;
        uint16_t angle;
        uint8_t light, halo, radius, zone;
    };
    std::unique_ptr<Pixel[]> map_;
    uint16_t width_ = 0, height_ = 0, side_ = 0;
    int originX_ = 0, originY_ = 0;
    uint32_t previousMs_ = 0, surgeMs_ = 0;
    uint32_t phaseTicks_ = 0;
    bool clockStarted_ = false, surging_ = false, quiet_ = false;
};
}
