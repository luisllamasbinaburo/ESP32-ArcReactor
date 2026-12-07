// Just enough of M5Unified to run the ArcReactor sketch on a PC: a 135 x 240 RGB565
// screen, scripted buttons (click / hold), IMU, battery and a silent speaker.
#pragma once
#include "Arduino.h"
#include <algorithm>
#include <vector>

constexpr uint16_t TFT_BLACK = 0x0000;

class SimDisplay {
public:
    static constexpr int PANEL_W = 135, PANEL_H = 240;
    std::vector<uint16_t> pixels = std::vector<uint16_t>(PANEL_W * PANEL_H);
    int frames = 0;
    bool swapBytes = false;

    int width() const { return PANEL_W; }
    int height() const { return PANEL_H; }
    void setRotation(int) {}
    void setBrightness(int) {}
    void setSwapBytes(bool v) { swapBytes = v; }
    void fillScreen(uint16_t c) { std::fill(pixels.begin(), pixels.end(), c); }
    void println(const char* s) { std::printf("Display: %s\n", s); }
    uint16_t readPixel(int x, int y) const { return pixels[size_t(y) * PANEL_W + x]; }

    void pushImage(int x0, int y0, int w, int h, const uint16_t* data) {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                if (x0 + x < PANEL_W && y0 + y < PANEL_H) pixels[size_t(y0 + y) * PANEL_W + x0 + x] = data[size_t(y) * w + x];
        ++frames;
    }
    void pushImageRotateZoom(float, float, float, float, float, float, float, int w, int h, const uint16_t* data) {
        pushImage(0, 0, w, h, data);  // the simulated screen is always the native size
    }
};

// Button with the same click / hold events as M5Unified. The simulator sets `down`.
class SimButton {
public:
    bool down = false;
    void setHoldThresh(uint32_t ms) { holdMs_ = ms; }
    bool wasClicked() const { return clicked_; }
    bool wasHold() const { return hold_; }
    bool wasPressed() const { return down && !prev_; }

    void update(uint32_t now) {
        clicked_ = hold_ = false;
        if (down && !prev_) { pressMs_ = now; held_ = false; }
        if (down && !held_ && now - pressMs_ >= holdMs_) { hold_ = true; held_ = true; }
        if (!down && prev_ && !held_) clicked_ = true;
        prev_ = down;
    }

private:
    bool prev_ = false, clicked_ = false, hold_ = false, held_ = false;
    uint32_t pressMs_ = 0, holdMs_ = 500;
};

struct SimImu {
    float ax = 0, ay = -1, az = 0;   // standing upright
    bool isEnabled() const { return true; }
    uint32_t update() { return 1; }
    bool getAccel(float* x, float* y, float* z) { *x = ax; *y = ay; *z = az; return true; }
};

struct SimPower {
    int level = 87;
    bool charging = false;
    int32_t getBatteryLevel() { return level; }
    bool isCharging() { return charging; }
};

struct SimSpeaker {
    int tones = 0;
    void setVolume(uint8_t) {}
    bool tone(float, uint32_t) { ++tones; return true; }
};

struct SimConfig {
    bool internal_imu = true, internal_spk = true;
};

struct SimM5 {
    SimDisplay Display;
    SimButton BtnA, BtnB;
    SimImu Imu;
    SimPower Power;
    SimSpeaker Speaker;
    SimConfig config() { return {}; }
    void begin(SimConfig) {}
    void update() { BtnA.update(millis()); BtnB.update(millis()); }
};
inline SimM5 M5;
