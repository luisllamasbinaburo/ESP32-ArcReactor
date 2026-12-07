// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
// Minimal host adapter; the real sketch and renderer run without substitutions.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
static uint32_t simMillis = 0;
inline uint32_t millis() { return simMillis; }
inline void delay(uint32_t ms) { simMillis += ms; }
constexpr uint16_t TFT_BLACK = 0;
struct SimButton {
    bool pending = false, down = false, previous = false;
    bool wasPressed() const { return down && !previous; }
    void update() { previous=down; down=pending; }
};
struct SimDisplay {
    std::vector<uint16_t> pixels = std::vector<uint16_t>(135*240);
    bool swap = false;
    int frames = 0;
    int width() const { return 135; }
    int height() const { return 240; }
    void setRotation(int) {}
    void setBrightness(int) {}
    void setSwapBytes(bool v) { swap=v; }
    void fillScreen(uint16_t c) { std::fill(pixels.begin(),pixels.end(),c); }
    void println(const char*) {}
    void pushImageRotateZoom(float dx,float dy,float sx,float sy,float,
        float zx,float zy,int w,int h,const uint16_t* p) {
        for(int y=0;y<height();++y) for(int x=0;x<width();++x) {
            const int ix=int(std::floor((x-dx)/zx+sx+0.5f));
            const int iy=int(std::floor((y-dy)/zy+sy+0.5f));
            if(ix>=0 && iy>=0 && ix<w && iy<h) pixels[size_t(y)*width()+x]=p[size_t(iy)*w+ix];
        }
        ++frames;
    }
};
struct SimM5 {
    struct Config { bool internal_imu=true, internal_spk=true; };
    SimDisplay Display;
    SimButton BtnA, BtnB;
    Config config() { return {}; }
    void begin(Config) {}
    void update() { BtnA.update(); BtnB.update(); }
};
static SimM5 M5;
