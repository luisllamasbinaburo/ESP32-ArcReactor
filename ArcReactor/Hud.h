// ESP32-ArcReactor - procedural arc reactor for M5Stack devices
// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
//
// Instrument read-out above and below the reactor, drawn with a tiny built-in 3x5 font
// so it does not depend on the display library.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "Reactor.h"

namespace arc {

struct HudInfo {
    const char* status;     // big label under the reactor ("ONLINE", "SURGE"...)
    const char* hint;       // small line under the title
    const char* colorName;  // current palette
    int battery;            // percent, or -1 if unknown
    bool charging;
    float output;           // reactor output, ~0..1.5
    Color accent;           // palette color
    bool alert;             // blink the status (low power)
};

// Draws the HUD into a width x height RGB565 buffer. The reactor occupies the
// rows [top, top + side); the HUD uses the free rows above and below it.
void drawHud(uint16_t* pixels, int width, int height, int top, int side,
             const HudInfo& info, uint32_t nowMs);

// Text in the 3x5 font, centered horizontally (x < 0) or from x, scaled by `scale`.
void drawText(uint16_t* pixels, int width, int height, int x, int y, const char* text,
              uint16_t color, int scale = 1);
int textWidth(const char* text, int scale = 1);

uint16_t toRgb565(float r, float g, float b);

}  // namespace arc
