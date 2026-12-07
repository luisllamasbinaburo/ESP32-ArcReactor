// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include <M5Unified.h>
#include "Config.h"
#include "Reactor.h"

arc::Reactor reactor;
uint16_t pixels[config::RenderWidth * config::RenderHeight];
bool ready = false;
uint32_t lastFrame = 0;

void setup() {
    auto cfg = M5.config();
    cfg.internal_imu = false;
    cfg.internal_spk = false;
    M5.begin(cfg);
    M5.Display.setRotation(0);
    M5.Display.setBrightness(config::Brightness);
    M5.Display.setSwapBytes(true);
    M5.Display.fillScreen(TFT_BLACK);
    ready = reactor.begin(config::RenderWidth, config::RenderHeight);
    if (!ready) M5.Display.println("Not enough memory");
    lastFrame = millis() - config::FrameIntervalMs;
}

void loop() {
    M5.update();
    const uint32_t now = millis();
    if (M5.BtnA.wasPressed()) reactor.surge(now);
    if (M5.BtnB.wasPressed()) reactor.setQuiet(!reactor.quiet());
    if (!ready || uint32_t(now - lastFrame) < config::FrameIntervalMs) {
        delay(1);
        return;
    }
    lastFrame = now;
    if (!reactor.render(pixels, config::RenderWidth * config::RenderHeight, now)) return;
    const float sx = float(M5.Display.width()) / config::RenderWidth;
    const float sy = float(M5.Display.height()) / config::RenderHeight;
    const float zoom = sx < sy ? sx : sy;
    M5.Display.pushImageRotateZoom((M5.Display.width()-1)*0.5f,
        (M5.Display.height()-1)*0.5f, (config::RenderWidth-1)*0.5f,
        (config::RenderHeight-1)*0.5f, 0, zoom, zoom,
        config::RenderWidth, config::RenderHeight, pixels);
}
