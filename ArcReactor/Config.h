// ESP32-ArcReactor - procedural arc reactor for M5Stack devices
// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
//
// Settings you may want to change.
#pragma once
#include <stdint.h>
#include "Reactor.h"

namespace config {

// Frame buffer size: the M5StickC Plus screen in portrait. Other screens get it scaled.
constexpr uint16_t FrameWidth = 135;
constexpr uint16_t FrameHeight = 240;
constexpr uint32_t FrameIntervalMs = 33;  // ~30 fps cap

constexpr uint8_t Brightness = 200;       // display backlight, 0..255
constexpr bool StartOnBoot = true;        // run the ignition sequence at power-up
constexpr bool ShowHud = true;            // HUD visible at start (hold B to toggle)
constexpr uint32_t HoldMs = 800;          // long press time for the buttons

// Sound effects on the built-in buzzer
constexpr bool SoundEnabled = true;
constexpr uint8_t SoundVolume = 96;       // 0..255

// Tilting the device moves the reflections on the metal
constexpr bool TiltLighting = true;
constexpr float TiltGain = 2.5f;          // light movement per g of tilt
constexpr float TiltSettle = 0.02f;       // how fast the light drifts back (0..1 per frame)

// Battery
constexpr uint32_t BatteryPollMs = 5000;
constexpr int LowBatteryPercent = 15;     // below this (and not charging): low power mode

struct Palette {
    const char* name;
    arc::Color color;
};

// Press B to cycle through these
constexpr Palette Palettes[] = {
    {"CYAN", {0.30f, 0.80f, 1.00f}},
    {"ICE", {0.70f, 0.90f, 1.00f}},
    {"AMBER", {1.00f, 0.55f, 0.12f}},
    {"CRIMSON", {1.00f, 0.16f, 0.20f}},
    {"VENOM", {0.35f, 1.00f, 0.40f}},
    {"VIOLET", {0.65f, 0.35f, 1.00f}},
};
constexpr uint8_t PaletteCount = sizeof(Palettes) / sizeof(Palettes[0]);

}  // namespace config
