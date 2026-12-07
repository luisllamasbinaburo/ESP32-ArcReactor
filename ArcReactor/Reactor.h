// ESP32-ArcReactor - procedural arc reactor for M5Stack devices
// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
//
// Portable renderer: no Arduino or display dependencies, so the same code runs on the
// ESP32 and in the desktop simulator. It draws a square reactor into an RGB565 buffer.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace arc {

struct Color {
    float r, g, b;
};

enum class Phase : uint8_t { Off, Ignition, Online, Shutdown };

class Reactor {
public:
    ~Reactor();

    // Builds the geometry cache for a reactor of `side` x `side` pixels (64..320).
    // Returns false if the cache cannot be allocated.
    bool begin(uint16_t side);
    uint16_t side() const { return side_; }

    void powerOn(uint32_t nowMs);   // starts the ignition sequence (ignored if not off)
    void powerOff(uint32_t nowMs);  // starts the shutdown sequence (ignored if not online)
    void surge(uint32_t nowMs);     // power surge with a shockwave (only while online)

    void setTint(const Color& tint) { tint_ = tint; }
    // Light direction offset, -1..1 on each axis (e.g. from the IMU). 0,0 = light from upper left.
    void setLight(float x, float y);
    // Low power: dimmer output with occasional brownouts.
    void setLowPower(bool low) { lowPower_ = low; }

    // Advances the state machine and draws the reactor. `stride` is the row length of
    // `dst` in pixels; the reactor is drawn at dst[0 .. side-1][0 .. side-1].
    void render(uint16_t* dst, size_t stride, uint32_t nowMs);

    Phase phase() const { return phase_; }
    float progress() const { return progress_; }  // 0..1 through ignition / shutdown
    float output() const { return output_; }      // overall light output of the last frame, ~0..1.5
    bool surging() const { return surging_; }
    bool lowPower() const { return lowPower_; }

private:
    // Cached geometry for one quadrant. The design is mirror symmetric on both axes,
    // so one quadrant is enough: lighting flips the normals for the other three.
    struct Cell {
        uint8_t albedo[3];   // surface color, 0..255
        int8_t nx, ny;       // surface normal (x right, y down), -127..127
        uint8_t nz;          // normal z (towards the viewer), 0..255
        uint8_t gloss;       // specular strength
        uint8_t emit;        // emitted light mask
        uint8_t bloomInner;  // blurred light of the core and the chamber
        uint8_t bloomOuter;  // blurred light of the outer ring
        uint8_t group;       // which light group emits here (see Reactor.cpp)
        uint8_t radius;      // distance to the center, 200 = reactor edge
        uint16_t angle;      // angle in the quadrant, 0..16384 = 0..90 degrees
    };

    void update(uint32_t nowMs);
    void computeLevels(uint32_t nowMs);

    Cell* cells_ = nullptr;
    uint16_t side_ = 0, quad_ = 0;

    Phase phase_ = Phase::Off;
    uint32_t phaseStartMs_ = 0, surgeStartMs_ = 0;
    bool surging_ = false, lowPower_ = false;
    float progress_ = 0, output_ = 0;

    Color tint_{0.30f, 0.80f, 1.00f};
    float light_[3] = {0, 0, 1};
    float half_[3] = {0, 0, 1};

    // Per-frame light levels of each group
    float core_ = 0, chamber_ = 0, rim_ = 0, boost_ = 0;
    float block_[10] = {};
    float shockRadius_ = -1, shockPower_ = 0;
};

}  // namespace arc
