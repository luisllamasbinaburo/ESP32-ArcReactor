// ESP32-ArcReactor - procedural arc reactor for M5Stack devices
// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include "Hud.h"
#include <stdio.h>

namespace arc {
namespace {

// 3x5 glyphs: five rows of three bits, the left pixel is bit 2.
struct Glyph {
    char c;
    uint8_t rows[5];
};
constexpr Glyph Font[] = {
    {'A', {2, 5, 7, 5, 5}}, {'B', {6, 5, 6, 5, 6}}, {'C', {3, 4, 4, 4, 3}}, {'D', {6, 5, 5, 5, 6}},
    {'E', {7, 4, 6, 4, 7}}, {'F', {7, 4, 6, 4, 4}}, {'G', {3, 4, 5, 5, 3}}, {'H', {5, 5, 7, 5, 5}},
    {'I', {7, 2, 2, 2, 7}}, {'J', {1, 1, 1, 5, 2}}, {'K', {5, 5, 6, 5, 5}}, {'L', {4, 4, 4, 4, 7}},
    {'M', {5, 7, 7, 5, 5}}, {'N', {6, 5, 5, 5, 5}}, {'O', {2, 5, 5, 5, 2}}, {'P', {6, 5, 6, 4, 4}},
    {'Q', {2, 5, 5, 6, 3}}, {'R', {6, 5, 6, 5, 5}}, {'S', {3, 4, 2, 1, 6}}, {'T', {7, 2, 2, 2, 2}},
    {'U', {5, 5, 5, 5, 7}}, {'V', {5, 5, 5, 5, 2}}, {'W', {5, 5, 7, 7, 5}}, {'X', {5, 5, 2, 5, 5}},
    {'Y', {5, 5, 2, 2, 2}}, {'Z', {7, 1, 2, 4, 7}}, {'0', {7, 5, 5, 5, 7}}, {'1', {2, 6, 2, 2, 7}},
    {'2', {6, 1, 2, 4, 7}}, {'3', {6, 1, 2, 1, 6}}, {'4', {5, 5, 7, 1, 1}}, {'5', {7, 4, 6, 1, 6}},
    {'6', {3, 4, 6, 5, 2}}, {'7', {7, 1, 2, 2, 2}}, {'8', {2, 5, 2, 5, 2}}, {'9', {2, 5, 3, 1, 6}},
    {'-', {0, 0, 7, 0, 0}}, {'.', {0, 0, 0, 0, 2}}, {'/', {1, 1, 2, 4, 4}}, {'%', {5, 1, 2, 4, 5}},
    {':', {0, 2, 0, 2, 0}}, {'+', {0, 2, 7, 2, 0}},
};

const uint8_t* glyph(char c) {
    if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    for (const Glyph& g : Font)
        if (g.c == c) return g.rows;
    return nullptr;  // space and unknown characters are blank
}

void fillRect(uint16_t* p, int w, int h, int x, int y, int rw, int rh, uint16_t c) {
    for (int j = y; j < y + rh; ++j)
        for (int i = x; i < x + rw; ++i)
            if (i >= 0 && j >= 0 && i < w && j < h) p[size_t(j) * w + i] = c;
}

uint16_t shade(const Color& c, float k) { return toRgb565(c.r * k, c.g * k, c.b * k); }

}  // namespace

uint16_t toRgb565(float r, float g, float b) {
    auto q = [](float v, int max) { return uint16_t((v < 0 ? 0 : (v > 1 ? 1 : v)) * max + 0.5f); };
    return uint16_t((q(r, 31) << 11) | (q(g, 63) << 5) | q(b, 31));
}

int textWidth(const char* text, int scale) {
    int n = 0;
    while (text[n]) ++n;
    return n ? (n * 4 - 1) * scale : 0;
}

void drawText(uint16_t* p, int w, int h, int x, int y, const char* text, uint16_t color, int scale) {
    if (x < 0) x = (w - textWidth(text, scale)) / 2;
    for (const char* s = text; *s; ++s, x += 4 * scale) {
        const uint8_t* rows = glyph(*s);
        if (!rows) continue;
        for (int j = 0; j < 5; ++j)
            for (int i = 0; i < 3; ++i)
                if (rows[j] & (4 >> i)) fillRect(p, w, h, x + i * scale, y + j * scale, scale, scale, color);
    }
}

void drawHud(uint16_t* p, int w, int h, int top, int side, const HudInfo& info, uint32_t nowMs) {
    const int above = top, below = h - top - side;
    if (above < 40 || below < 40) return;  // no room: the reactor alone

    const uint16_t bright = shade(info.accent, 0.95f);
    const uint16_t muted = shade(info.accent, 0.42f);
    const uint16_t faint = shade(info.accent, 0.18f);
    char line[32];

    // Title block
    drawText(p, w, h, -1, top - 42, "ARC REACTOR", bright, 2);
    drawText(p, w, h, -1, top - 25, info.hint, muted);
    for (int x = 10; x < w - 10; ++x) p[size_t(top - 14) * w + x] = faint;
    for (int x = 10; x < w - 10; x += 8) fillRect(p, w, h, x, top - 16, 1, 2, faint);

    // Status: blinks when there is an alert
    const int y0 = top + side + 6;
    if (!info.alert || (nowMs / 400) % 2 == 0) drawText(p, w, h, -1, y0, info.status, bright, 2);

    // Battery on the left, color name on the right
    if (info.battery >= 0)
        snprintf(line, sizeof line, "BAT %d%%%s", info.battery, info.charging ? "+" : "");
    else
        snprintf(line, sizeof line, "BAT --");
    drawText(p, w, h, 10, y0 + 16, line, muted);
    drawText(p, w, h, w - 10 - textWidth(info.colorName), y0 + 16, info.colorName, muted);

    // Output meter: 24 segments, lit up to the current output
    const int segments = 24, segW = 3, gap = 1;
    const int meterW = segments * (segW + gap) - gap, mx = (w - meterW) / 2, my = y0 + 25;
    const float level = info.output / 1.5f;
    for (int i = 0; i < segments; ++i) {
        const bool on = (i + 0.5f) / segments < level;
        const bool peak = i >= segments * 2 / 3;
        fillRect(p, w, h, mx + i * (segW + gap), my, segW, 6, on ? (peak ? bright : muted) : faint);
    }
}

}  // namespace arc
