// PC simulator for the ArcReactor sketch.
//
// Compiles the real sketch (ArcReactor.ino + its .cpp files) against fake Arduino / M5Unified
// headers, plays a scripted session (ignition, tilt, surge, every color, shutdown) and saves
// the screen inside a drawn M5StickC Plus body:
//   frames/frame-NNN.png  every frame of the demo, turned into demo.gif by make_images.sh
//   ignition.png          the ignition sequence, step by step
//   modes.png             online, surge, low power, HUD hidden, offline
//   palettes.png          the six colors
//   closeup.png           the reactor alone at 320 x 320
//
// Usage: arc_sim <output folder>

#include "Arduino.h"
#include "M5Unified.h"
#include "../../ArcReactor/ArcReactor.ino"

#include <filesystem>
#include <string>
#include <vector>

// ---------------------------------------------------------------- device frame

static constexpr int SCREEN_W = SimDisplay::PANEL_W, SCREEN_H = SimDisplay::PANEL_H;
static constexpr int PAD_X = 14, PAD_TOP = 20, PAD_BOTTOM = 62, BEZEL = 5;
static constexpr int IMG_W = SCREEN_W + 2 * PAD_X, IMG_H = SCREEN_H + PAD_TOP + PAD_BOTTOM;

static constexpr uint32_t CLEAR = 0x01000000;  // transparent: not a real RGB888 color
static constexpr uint32_t BODY = 0xFF6A13, BODY_EDGE = 0xC4500C, BEZEL_COLOR = 0x050506, BUTTON = 0x2A2A30;

struct Image {
    int w = 0, h = 0;
    std::vector<uint32_t> px;
    Image(int W, int H, uint32_t fill = CLEAR) : w(W), h(H), px(size_t(W) * H, fill) {}
    uint32_t& at(int x, int y) { return px[size_t(y) * w + x]; }
};

static bool InRoundRect(int x, int y, int x0, int y0, int w, int h, int r) {
    if (x < x0 || y < y0 || x >= x0 + w || y >= y0 + h) return false;
    const int cx = x < x0 + r ? x0 + r : (x >= x0 + w - r ? x0 + w - r - 1 : x);
    const int cy = y < y0 + r ? y0 + r : (y >= y0 + h - r ? y0 + h - r - 1 : y);
    return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r;
}

static uint32_t Rgb888(uint16_t c) {
    const uint32_t r = (c >> 11) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
    return (r << 16) | (g << 8) | b;
}

// Screen contents drawn inside a stick-shaped body (just the shape, no logos)
static Image ComposeFrame() {
    Image img(IMG_W, IMG_H);
    const int buttonW = 46, buttonH = 18;
    const int buttonX = (IMG_W - buttonW) / 2, buttonY = PAD_TOP + SCREEN_H + BEZEL + 18;
    for (int y = 0; y < IMG_H; ++y)
        for (int x = 0; x < IMG_W; ++x) {
            uint32_t c = CLEAR;
            if (InRoundRect(x, y, 0, 0, IMG_W, IMG_H, 18)) c = BODY_EDGE;
            if (InRoundRect(x, y, 2, 2, IMG_W - 4, IMG_H - 4, 16)) c = BODY;
            if (InRoundRect(x, y, PAD_X - BEZEL, PAD_TOP - BEZEL, SCREEN_W + 2 * BEZEL, SCREEN_H + 2 * BEZEL, 4)) c = BEZEL_COLOR;
            if (InRoundRect(x, y, buttonX, buttonY, buttonW, buttonH, 6)) c = BUTTON;
            img.at(x, y) = c;
        }
    for (int y = 0; y < SCREEN_H; ++y)
        for (int x = 0; x < SCREEN_W; ++x) img.at(x + PAD_X, y + PAD_TOP) = Rgb888(M5.Display.readPixel(x, y));
    return img;
}

// Several images side by side with a transparent gap
static Image SideBySide(const std::vector<Image>& images, int gap) {
    int w = 0, h = 0;
    for (const Image& i : images) { w += i.w + gap; h = std::max(h, i.h); }
    Image out(w - gap, h);
    int x0 = 0;
    for (const Image& i : images) {
        for (int y = 0; y < i.h; ++y)
            for (int x = 0; x < i.w; ++x) out.at(x0 + x, y) = i.px[size_t(y) * i.w + x];
        x0 += i.w + gap;
    }
    return out;
}

// ---------------------------------------------------------------- PNG (stored deflate, no zlib)

static uint32_t Crc32(const uint8_t* data, size_t len, uint32_t crc = 0) {
    crc = ~crc;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

static void WritePng(const std::string& path, const Image& img, int scale = 1) {
    const int w = img.w * scale, h = img.h * scale;
    std::vector<uint8_t> raw;
    raw.reserve(size_t(h) * (w * 4 + 1));
    for (int y = 0; y < h; y++) {
        raw.push_back(0);  // filter: none
        for (int x = 0; x < w; x++) {
            const uint32_t c = img.px[size_t(y / scale) * img.w + x / scale];
            const bool clear = c == CLEAR;
            raw.push_back(clear ? 0 : (c >> 16) & 255);
            raw.push_back(clear ? 0 : (c >> 8) & 255);
            raw.push_back(clear ? 0 : c & 255);
            raw.push_back(clear ? 0 : 255);
        }
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    for (size_t pos = 0; pos < raw.size(); pos += 65535) {
        const size_t n = std::min<size_t>(65535, raw.size() - pos);
        z.push_back(pos + n == raw.size() ? 1 : 0);
        z.push_back(uint8_t(n & 255)); z.push_back(uint8_t(n >> 8));
        z.push_back(uint8_t(~n & 255)); z.push_back(uint8_t((~n >> 8) & 255));
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
    }
    uint32_t a = 1, b = 0;
    for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    const uint32_t adler = (b << 16) | a;
    for (int i = 3; i >= 0; i--) z.push_back((adler >> (i * 8)) & 255);

    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) { std::printf("Cannot write %s\n", path.c_str()); std::exit(1); }
    auto be32 = [&](uint32_t v) { uint8_t t[4] = {uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v)}; std::fwrite(t, 1, 4, f); };
    auto chunk = [&](const char* type, const std::vector<uint8_t>& data) {
        be32(uint32_t(data.size()));
        std::vector<uint8_t> td(type, type + 4);
        td.insert(td.end(), data.begin(), data.end());
        std::fwrite(td.data(), 1, td.size(), f);
        be32(Crc32(td.data(), td.size()));
    };
    std::fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    chunk("IHDR", {uint8_t(w >> 24), uint8_t(w >> 16), uint8_t(w >> 8), uint8_t(w),
                   uint8_t(h >> 24), uint8_t(h >> 16), uint8_t(h >> 8), uint8_t(h), 8, 6, 0, 0, 0});
    chunk("IDAT", z);
    chunk("IEND", {});
    std::fclose(f);
}

// ---------------------------------------------------------------- script

static constexpr uint32_t FRAME_MS = 50;  // 20 fps: keeps the GIF small

// Runs one frame of the sketch
static void Frame() {
    SimAdvance(FRAME_MS);
    loop();
}

// Runs frames until the simulated clock reaches `ms`, calling `each` after every frame
template <typename F>
static void RunUntil(uint32_t ms, F each) {
    while (millis() + FRAME_MS <= ms) {
        Frame();
        each();
    }
}
static void RunUntil(uint32_t ms) { RunUntil(ms, [] {}); }

int main(int argc, char** argv) {
    std::string out = argc > 1 ? argv[1] : ".";
    if (out.back() != '/' && out.back() != '\\') out += '/';
    const std::string frames = out + "frames/";
    std::filesystem::create_directories(frames);

    // Button presses and tilt of the demo, by time in ms
    struct Press { uint32_t at, length; SimButton* button; };
    const std::vector<Press> presses = {
        {6400, 120, &M5.BtnA},                                   // surge
        {8200, 120, &M5.BtnB}, {9000, 120, &M5.BtnB}, {9800, 120, &M5.BtnB},   // colors
        {10600, 120, &M5.BtnB}, {11400, 120, &M5.BtnB}, {12200, 120, &M5.BtnB},
        {13000, 1000, &M5.BtnA},                                 // hold: shutdown
    };
    const uint32_t demoEnd = 16400;

    std::vector<Image> ignition, palettes, modes;
    const std::vector<uint32_t> ignitionShots = {550, 1250, 1900, 2400, 3150};
    const std::vector<uint32_t> paletteShots = {4000, 8800, 9600, 10400, 11200, 12000};

    setup();
    if (!ready) { std::printf("Reactor allocation failed\n"); return 1; }

    int index = 0;
    RunUntil(demoEnd, [&] {
        const uint32_t now = millis();
        M5.BtnA.down = M5.BtnB.down = false;
        for (const Press& p : presses) if (now >= p.at && now < p.at + p.length) p.button->down = true;
        // A gentle wobble to show the reflections following the tilt
        const float wobble = now > 4200 && now < 6200 ? std::sin((now - 4200) * 0.0047f) : 0;
        M5.Imu.ax = 0.35f * wobble;
        M5.Imu.az = 0.2f * wobble;

        char name[32];
        std::snprintf(name, sizeof name, "frame-%03d.png", index++);
        const Image img = ComposeFrame();
        WritePng(frames + name, img);
        for (uint32_t t : ignitionShots) if (now == t) ignition.push_back(img);
        for (uint32_t t : paletteShots) if (now == t) palettes.push_back(img);
        if (now == 4000 || now == 6800) modes.push_back(img);   // online, surge
    });
    const Image offline = ComposeFrame();
    std::printf("Demo: %d frames, %d tones\n", index, M5.Speaker.tones);

    // Low power: the battery drops below the threshold
    M5.BtnA.down = true; Frame(); M5.BtnA.down = false; Frame();   // ignite again
    RunUntil(millis() + 4000);
    M5.Power.level = 9;
    RunUntil(millis() + config::BatteryPollMs + 400);
    modes.push_back(ComposeFrame());
    M5.Power.level = 87;
    RunUntil(millis() + config::BatteryPollMs + 400);

    // HUD hidden
    M5.BtnB.down = true;
    RunUntil(millis() + config::HoldMs + 100);
    M5.BtnB.down = false;
    RunUntil(millis() + 400);
    modes.push_back(ComposeFrame());
    modes.push_back(offline);

    if (ignition.size() != ignitionShots.size() || palettes.size() != paletteShots.size() || modes.size() != 5 ||
        hudVisible || reactor.phase() != arc::Phase::Online) {
        std::printf("The script did not reach every state\n");
        return 1;
    }
    WritePng(out + "ignition.png", SideBySide(ignition, 12), 2);
    WritePng(out + "palettes.png", SideBySide(palettes, 12), 2);
    WritePng(out + "modes.png", SideBySide(modes, 12), 2);

    // The reactor alone, at a higher resolution
    arc::Reactor big;
    if (!big.begin(320)) return 1;
    big.setTint(config::Palettes[0].color);
    std::vector<uint16_t> px(320 * 320);
    big.powerOn(0);
    big.render(px.data(), 320, 0);
    big.render(px.data(), 320, 4000);
    Image closeup(320, 320);
    for (int i = 0; i < 320 * 320; ++i) closeup.px[i] = Rgb888(px[i]);
    WritePng(out + "closeup.png", closeup);
    std::printf("Wrote images to %s\n", out.c_str());
    return 0;
}
