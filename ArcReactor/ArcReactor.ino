// ESP32-ArcReactor - procedural arc reactor for M5Stack devices
// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
//
// Button A: click = power surge (or ignition when off), hold = shutdown
// Button B: click = next color, hold = show / hide the HUD
// Tilt the device to move the reflections on the metal.
#include <M5Unified.h>
#include "Config.h"
#include "Hud.h"
#include "Reactor.h"

static arc::Reactor reactor;
static uint16_t frame[config::FrameWidth * config::FrameHeight];
static bool ready = false;
static bool hudVisible = config::ShowHud;
static uint8_t paletteIndex = 0;
static uint32_t lastFrameMs = 0, lastBatteryMs = 0;
static int battery = -1;
static bool charging = false, batteryRead = false;
static float accelBase[2] = {0, 0}, tilt[2] = {0, 0};
static bool tiltStarted = false;

// Simple pitch sweep for the sound effects
struct Sweep {
    float from = 0, to = 0;
    uint32_t startMs = 0, lengthMs = 0;
};
static Sweep sweep;

static void startSweep(float from, float to, uint32_t lengthMs, uint32_t nowMs) {
    sweep.from = from;
    sweep.to = to;
    sweep.startMs = nowMs;
    sweep.lengthMs = lengthMs;
}

static void beep(float frequency, uint32_t ms) {
    if (config::SoundEnabled) M5.Speaker.tone(frequency, ms);
}

static void playSound(uint32_t nowMs) {
    if (!config::SoundEnabled) return;
    const float p = reactor.progress();
    switch (reactor.phase()) {
    case arc::Phase::Ignition:
        // Rising whine that follows the flickering light
        if (reactor.output() > 0.15f) beep(150 + 1700 * p * p, 60);
        return;
    case arc::Phase::Shutdown:
        if (reactor.output() > 0.05f) beep(100 + 1400 * (1 - p) * (1 - p), 60);
        return;
    default:
        break;
    }
    const uint32_t age = nowMs - sweep.startMs;
    if (age < sweep.lengthMs) beep(sweep.from + (sweep.to - sweep.from) * age / sweep.lengthMs, 60);
}

static void applyPalette() { reactor.setTint(config::Palettes[paletteIndex].color); }

static void readBattery(uint32_t nowMs) {
    if (batteryRead && nowMs - lastBatteryMs < config::BatteryPollMs) return;
    batteryRead = true;
    lastBatteryMs = nowMs;
    const int32_t level = M5.Power.getBatteryLevel();
    battery = level >= 0 && level <= 100 ? int(level) : -1;
    charging = M5.Power.isCharging();
    reactor.setLowPower(battery >= 0 && battery < config::LowBatteryPercent && !charging);
}

// The light follows quick movements and drifts back when the device is still,
// so it works whatever the resting angle is.
static void readTilt() {
    if (!config::TiltLighting || !M5.Imu.isEnabled()) return;
    float ax, ay, az;
    M5.Imu.update();
    if (!M5.Imu.getAccel(&ax, &ay, &az)) return;
    const float a[2] = {ax, ay};
    for (int i = 0; i < 2; ++i) {
        if (!tiltStarted) accelBase[i] = a[i];
        accelBase[i] += (a[i] - accelBase[i]) * config::TiltSettle;
        tilt[i] += ((a[i] - accelBase[i]) * config::TiltGain - tilt[i]) * 0.3f;
    }
    tiltStarted = true;
    reactor.setLight(-tilt[0], tilt[1]);
}

static void handleButtons(uint32_t nowMs) {
    if (M5.BtnA.wasClicked()) {
        if (reactor.phase() == arc::Phase::Off) {
            reactor.powerOn(nowMs);
        } else if (reactor.phase() == arc::Phase::Online && !reactor.surging()) {
            reactor.surge(nowMs);
            startSweep(700, 2600, 450, nowMs);
        }
    }
    if (M5.BtnA.wasHold()) reactor.powerOff(nowMs);
    if (M5.BtnB.wasClicked()) {
        paletteIndex = (paletteIndex + 1) % config::PaletteCount;
        applyPalette();
        startSweep(1400, 2000, 70, nowMs);
    }
    if (M5.BtnB.wasHold()) hudVisible = !hudVisible;
}

static void drawFrame(uint32_t nowMs) {
    const int side = reactor.side();
    const int top = (config::FrameHeight - side) / 2;
    const int left = (config::FrameWidth - side) / 2;
    memset(frame, 0, sizeof frame);
    reactor.render(frame + top * config::FrameWidth + left, config::FrameWidth, nowMs);
    if (!hudVisible) return;

    char hint[24];
    arc::HudInfo info{};
    info.colorName = config::Palettes[paletteIndex].name;
    info.accent = config::Palettes[paletteIndex].color;
    info.battery = battery;
    info.charging = charging;
    info.output = reactor.output();
    switch (reactor.phase()) {
    case arc::Phase::Off:
        info.status = "OFFLINE";
        info.hint = "PRESS A TO IGNITE";
        break;
    case arc::Phase::Ignition:
        info.status = "IGNITION";
        snprintf(hint, sizeof hint, "SEQUENCE %d%%", int(reactor.progress() * 100));
        info.hint = hint;
        break;
    case arc::Phase::Online:
        info.status = reactor.surging() ? "SURGE" : (reactor.lowPower() ? "LOW POWER" : "ONLINE");
        info.alert = reactor.lowPower();
        snprintf(hint, sizeof hint, "OUTPUT %.2f GJ/S", reactor.output() * 3);
        info.hint = hint;
        break;
    case arc::Phase::Shutdown:
        info.status = "SHUTDOWN";
        info.hint = "POWERING DOWN";
        break;
    }
    arc::drawHud(frame, config::FrameWidth, config::FrameHeight, top, side, info, nowMs);
}

static void pushFrame() {
    const int w = M5.Display.width(), h = M5.Display.height();
    if (w == config::FrameWidth && h == config::FrameHeight) {
        M5.Display.pushImage(0, 0, w, h, frame);
        return;
    }
    // Other screens: scale to fit, keeping the aspect ratio
    const float sx = float(w) / config::FrameWidth, sy = float(h) / config::FrameHeight;
    const float zoom = sx < sy ? sx : sy;
    M5.Display.pushImageRotateZoom((w - 1) * 0.5f, (h - 1) * 0.5f,
                                   (config::FrameWidth - 1) * 0.5f, (config::FrameHeight - 1) * 0.5f,
                                   0, zoom, zoom, config::FrameWidth, config::FrameHeight, frame);
}

void setup() {
    auto cfg = M5.config();
    cfg.internal_imu = config::TiltLighting;
    cfg.internal_spk = config::SoundEnabled;
    M5.begin(cfg);
    M5.Display.setRotation(0);
    M5.Display.setBrightness(config::Brightness);
    M5.Display.setSwapBytes(true);  // the frame holds native-endian RGB565
    M5.Display.fillScreen(TFT_BLACK);
    M5.Speaker.setVolume(config::SoundVolume);
    M5.BtnA.setHoldThresh(config::HoldMs);
    M5.BtnB.setHoldThresh(config::HoldMs);

    ready = reactor.begin(config::FrameWidth < config::FrameHeight ? config::FrameWidth : config::FrameHeight);
    if (!ready) {
        M5.Display.println("Not enough memory");
        return;
    }
    applyPalette();
    const uint32_t now = millis();
    readBattery(now);
    if (config::StartOnBoot) reactor.powerOn(now);
    lastFrameMs = now - config::FrameIntervalMs;
}

void loop() {
    M5.update();
    const uint32_t now = millis();
    if (!ready) {
        delay(100);
        return;
    }
    handleButtons(now);
    if (now - lastFrameMs < config::FrameIntervalMs) {
        delay(1);
        return;
    }
    lastFrameMs = now;
    readBattery(now);
    readTilt();
    drawFrame(now);
    pushFrame();
    playSound(now);
}
