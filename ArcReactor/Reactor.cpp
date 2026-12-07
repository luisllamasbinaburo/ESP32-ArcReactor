// ESP32-ArcReactor - procedural arc reactor for M5Stack devices
// Copyright 2026 Luis Llamas. SPDX-License-Identifier: Apache-2.0
#include "Reactor.h"
#include <math.h>
#include <string.h>
#include <new>

namespace arc {
namespace {

constexpr float Pi = 3.14159265f;
constexpr float Tau = 6.28318531f;
constexpr int Sectors = 10;           // ten coils, ten glowing blocks
constexpr float Margin = 0.96f;       // reactor radius / half side: leaves room for the glow
constexpr uint8_t RadiusScale = 200;  // Cell::radius units per reactor radius

constexpr uint32_t IgnitionMs = 3600;
constexpr uint32_t ShutdownMs = 1900;
constexpr uint32_t SurgeMs = 1400;
constexpr uint32_t LoopMs = 6000;     // every idle animation repeats exactly every 6 s

// Light groups: each one can be switched on separately during ignition and shutdown
enum Group : uint8_t { None, Core, Chamber, Blocks, Rim };

inline float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
inline float smoothstep(float a, float b, float x) {
    const float t = clamp01((x - a) / (b - a));
    return t * t * (3 - 2 * t);
}
inline float maxf(float a, float b) { return a > b ? a : b; }

uint32_t hash(uint32_t x) {
    x ^= x >> 16; x *= 0x7feb352dU;
    x ^= x >> 15; x *= 0x846ca68bU;
    return x ^ (x >> 16);
}
float noise(uint32_t seed) { return (hash(seed) & 0xFFFF) / 65535.0f; }

// A fluorescent tube warming up: random strikes, more and more often lit, then steady.
float strike(float t, float start, float length, uint32_t seed) {
    if (t < start) return 0;
    const float k = (t - start) / length;
    if (k >= 1) return 1;
    const uint32_t slot = uint32_t((t - start) * 1000) / 45;  // new random state every 45 ms
    return noise(seed * 977 + slot) < 0.2f + 0.8f * k ? 0.5f + 0.5f * k : 0.03f;
}

// A brief flash and settle, used when each block of the ring lights up.
float ignite(float t, float start) {
    const float x = t - start;
    if (x <= 0) return 0;
    const float bump = x < 0.25f ? 0.7f * sinf(Pi * x / 0.25f) : 0;
    return smoothstep(0, 0.16f, x) + bump;
}

uint16_t rgb565(float r, float g, float b) {
    // Overexposed channels bleed into the others, so a hot core turns white, not flat cyan.
    const float m = maxf(r, maxf(g, b));
    if (m > 1) {
        const float spill = (m - 1) * 0.5f;
        r += spill; g += spill; b += spill;
    }
    return uint16_t((uint16_t(clamp01(r) * 31 + 0.5f) << 11) |
                    (uint16_t(clamp01(g) * 63 + 0.5f) << 5) |
                    uint16_t(clamp01(b) * 31 + 0.5f));
}

// ------------------------------------------------------------------- geometry

struct Sample {
    float r, g, b;   // albedo
    float nr, nt;    // normal: radial and tangential components (z follows)
    float gloss, emit;
    uint8_t group;
};

void setMetal(Sample& s, float r, float g, float b, float gloss) {
    s.r = r; s.g = g; s.b = b; s.gloss = gloss;
}

// Distance to the nearest edge of a hexagonal cell (unit spacing): 0 on the edge, 0.5 at the center.
float hexEdge(float x, float y) {
    const float rx = 1, ry = 1.7320508f;
    auto wrap = [](float v, float m) { return v - m * floorf(v / m) - m * 0.5f; };
    const float ax = wrap(x, rx), ay = wrap(y, ry);
    const float bx = wrap(x - rx * 0.5f, rx), by = wrap(y - ry * 0.5f, ry);
    const bool a = ax * ax + ay * ay < bx * bx + by * by;
    const float gx = fabsf(a ? ax : bx), gy = fabsf(a ? ay : by);
    return 0.5f - maxf(gx * 0.5f + gy * 0.8660254f, gx);
}

// The reactor seen from the front. u, v in reactor radii, y down. Radii from the center:
//   0.00-0.19 core lens with a honeycomb grille     0.19-0.24 polished bezel
//   0.24-0.36 light chamber with ten dark vanes     0.36-0.54 gunmetal ring
//   0.54-0.955 ten copper coils between translucent light blocks
//   0.955-1.0 outer housing with bolts
Sample geometry(float u, float v) {
    Sample s{0, 0, 0, 0, 0, 0, 0, None};  // background: only the glow shows
    const float r = sqrtf(u * u + v * v);
    if (r >= 1) return s;
    const float a = atan2f(v, u);
    // Coils are centered at the top and the bottom, so the design is symmetric on both axes
    const float sector = (a - Pi / 2) * Sectors / Tau;
    const float cell = sector - floorf(sector + 0.5f);  // -0.5..0.5, 0 = center of a coil
    const float arc = cell * Tau * r / Sectors;         // tangential distance to the coil center
    const float ac = fabsf(arc);

    if (r >= 0.955f) {
        // Outer housing: rounded profile, lit inner lip, a bolt over each coil
        const float p = (r - 0.955f) / 0.045f;
        setMetal(s, 0.20f, 0.22f, 0.25f, 0.55f);
        s.nr = (p - 0.5f) * 1.3f;
        if (p < 0.18f) { s.emit = 0.55f; s.group = Rim; }
        const float bt = arc, br = r - 0.978f, bd = sqrtf(bt * bt + br * br);
        if (bd < 0.014f) {
            setMetal(s, 0.48f, 0.50f, 0.54f, 0.9f);
            s.nr = br / 0.014f * 0.7f; s.nt = bt / 0.014f * 0.7f; s.emit = 0;
            if (fabsf(bt) < 0.0035f) setMetal(s, 0.05f, 0.05f, 0.06f, 0);
        }
        return s;
    }
    if (r >= 0.545f) {
        constexpr float CoilHalf = 0.105f, BracketHalf = 0.122f, Turns = 7;
        if (ac < BracketHalf && r > 0.595f && r < 0.905f) {
            if (r < 0.645f || r > 0.855f) {
                // Gunmetal brackets holding each end of the coil, with chamfered edges
                setMetal(s, 0.30f, 0.32f, 0.35f, 0.6f);
                const float edge = (ac - (BracketHalf - 0.016f)) / 0.016f;
                if (edge > 0) s.nt = (arc > 0 ? 1 : -1) * edge * 0.8f;
                if (r < 0.61f) s.nr = -0.7f;
                if (r > 0.89f) s.nr = 0.7f;
                if (fabsf(r - 0.632f) < 0.004f || fabsf(r - 0.868f) < 0.004f) setMetal(s, 0.08f, 0.08f, 0.09f, 0);
                return s;
            }
            if (ac < CoilHalf) {
                // Copper winding: each turn is a small cylinder that catches the light
                const float w = (arc + CoilHalf) / (2 * CoilHalf) * Turns;
                const float f = w - floorf(w);
                const float gap = f < 0.12f || f > 0.88f ? 0.25f : 1.0f;
                const float shade = 0.9f + 0.1f * cosf(r * 150);  // slightly uneven turns
                setMetal(s, 0.85f * gap * shade, 0.42f * gap * shade, 0.18f * gap * shade, 1.0f * gap);
                s.nt = (f - 0.5f) * 1.6f + arc / CoilHalf * 0.25f;
                return s;
            }
            setMetal(s, 0.02f, 0.02f, 0.03f, 0);  // shadow gap beside the winding
            return s;
        }
        // Translucent light block between two coils, with a ridge where two sectors meet
        setMetal(s, 0.08f, 0.13f, 0.16f, 0.55f);
        s.nt = (cell > 0 ? -1 : 1) * 0.3f;
        s.group = Blocks;
        float e = 0.72f + 0.28f * smoothstep(0.15f, 0.45f, fabsf(cell));
        if (fabsf(cell) > 0.488f) e *= 0.5f;                                      // ridge
        if (fabsf(r - 0.70f) < 0.006f || fabsf(r - 0.80f) < 0.006f) e *= 0.55f;   // steps
        if (r < 0.565f) e = 1.0f;                                                // bright inner lip
        e *= 0.45f + 0.55f * smoothstep(BracketHalf, BracketHalf + 0.07f, ac);    // the coil shades it
        if (r > 0.94f) e *= 0.7f;
        s.emit = e;
        return s;
    }
    if (r >= 0.36f) {
        // Gunmetal ring: bevelled edges, ten segment grooves and a notch at each coil
        const float p = (r - 0.36f) / 0.185f;
        setMetal(s, 0.26f, 0.27f, 0.29f, 0.35f);
        s.nr = (p - 0.5f) * 0.25f;
        if (p < 0.08f) s.nr = -0.65f;
        if (p > 0.92f) s.nr = 0.65f;
        if (fabsf(cell) > 0.49f) setMetal(s, 0.05f, 0.05f, 0.06f, 0);
        if (ac < 0.022f && p > 0.8f) setMetal(s, 0.04f, 0.04f, 0.05f, 0);
        if (fabsf(p - 0.45f) < 0.025f) { s.r *= 0.7f; s.g *= 0.7f; s.b *= 0.7f; }
        return s;
    }
    if (r >= 0.24f) {
        // Light chamber around the core, crossed by dark vanes between the coils
        const float vane = (0.5f - fabsf(cell)) * Tau * r / Sectors;
        if (vane < 0.028f) {
            setMetal(s, 0.15f, 0.16f, 0.18f, 0.5f);
            s.nt = (cell > 0 ? 1 : -1) * (1 - vane / 0.028f) * 0.6f;
            return s;
        }
        s.group = Chamber;
        s.emit = 0.75f + 0.25f * smoothstep(0.24f, 0.33f, r);
        setMetal(s, 0.05f, 0.08f, 0.10f, 0.3f);
        return s;
    }
    if (r >= 0.19f) {
        // Polished bezel around the lens
        const float p = (r - 0.19f) / 0.05f;
        setMetal(s, 0.62f, 0.65f, 0.70f, 1.0f);
        s.nr = (p - 0.5f) * 1.5f;
        return s;
    }
    // Core lens: bright glass behind a honeycomb grille
    s.group = Core;
    s.emit = 1.0f - 0.12f * r / 0.19f;
    setMetal(s, 0.04f, 0.06f, 0.08f, 0.35f);
    s.nr = r / 0.19f * 0.45f;
    if (hexEdge(u / 0.042f, v / 0.042f) < 0.07f) {
        s.emit *= 0.62f;
        setMetal(s, 0.12f, 0.15f, 0.18f, 0.5f);
    }
    return s;
}

// Box blur along one line of a quadrant. Index -k mirrors to k (the image is symmetric);
// beyond the outer edge there is no light.
void blurLine(const float* in, float* out, int n, int step, int radius) {
    for (int i = 0; i < n; ++i) {
        float sum = 0;
        for (int k = i - radius; k <= i + radius; ++k) {
            const int j = k < 0 ? -k : k;
            if (j < n) sum += in[j * step];
        }
        out[i * step] = sum / (2 * radius + 1);
    }
}

// Three box blurs in each direction are close to a Gaussian blur.
void blur(float* img, float* tmp, int n, int radius) {
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < n; ++y) blurLine(img + y * n, tmp + y * n, n, 1, radius);
        for (int x = 0; x < n; ++x) blurLine(tmp + x, img + x, n, n, radius);
    }
}

}  // namespace

// ------------------------------------------------------------------- setup

Reactor::~Reactor() { delete[] cells_; }

bool Reactor::begin(uint16_t side) {
    if (side < 64 || side > 320) return false;
    const int quad = (side + 1) / 2;  // includes the center row/column when side is odd
    const size_t count = size_t(quad) * quad;
    Cell* cells = new (std::nothrow) Cell[count];
    float* light = new (std::nothrow) float[count * 4];  // inner, outer, 2 x scratch
    if (!cells || !light) {
        delete[] cells;
        delete[] light;
        return false;
    }
    float* inner = light;
    float* outer = light + count;
    float* tmpA = light + 2 * count;
    float* tmpB = light + 3 * count;

    const float center = (side - 1) * 0.5f;
    const float scale = side * 0.5f * Margin;
    const int first = side / 2;  // first column/row of the bottom-right quadrant
    constexpr int Super = 3;     // 3x3 samples per pixel for smooth edges

    for (int qy = 0; qy < quad; ++qy) {
        for (int qx = 0; qx < quad; ++qx) {
            const float px = (first + qx - center) / scale, py = (first + qy - center) / scale;
            float r = 0, g = 0, b = 0, nr = 0, nt = 0, gloss = 0, emit = 0;
            float bestEmit = 0;
            uint8_t group = None;
            for (int sy = 0; sy < Super; ++sy) {
                for (int sx = 0; sx < Super; ++sx) {
                    const float u = px + ((sx + 0.5f) / Super - 0.5f) / scale;
                    const float v = py + ((sy + 0.5f) / Super - 0.5f) / scale;
                    const Sample s = geometry(u, v);
                    r += s.r; g += s.g; b += s.b; nr += s.nr; nt += s.nt;
                    gloss += s.gloss; emit += s.emit;
                    if (s.emit > bestEmit) { bestEmit = s.emit; group = s.group; }
                }
            }
            const float n = Super * Super;
            r /= n; g /= n; b /= n; nr /= n; nt /= n; gloss /= n; emit /= n;

            // Radial/tangential normal to x/y using the pixel center angle
            const float dist = sqrtf(px * px + py * py);
            const float ca = dist > 0 ? px / dist : 1, sa = dist > 0 ? py / dist : 0;
            float nx = nr * ca - nt * sa, ny = nr * sa + nt * ca;
            const float len = sqrtf(nx * nx + ny * ny + 1);
            nx /= len; ny /= len;
            const float nz = 1 / len;

            const size_t i = size_t(qy) * quad + qx;
            Cell& c = cells[i];
            c.albedo[0] = uint8_t(clamp01(r) * 255 + 0.5f);
            c.albedo[1] = uint8_t(clamp01(g) * 255 + 0.5f);
            c.albedo[2] = uint8_t(clamp01(b) * 255 + 0.5f);
            c.nx = int8_t(nx * 127);
            c.ny = int8_t(ny * 127);
            c.nz = uint8_t(nz * 255);
            c.gloss = uint8_t(clamp01(gloss) * 255);
            c.emit = uint8_t(clamp01(emit) * 255);
            c.group = group;
            const float rad = dist * RadiusScale;
            c.radius = uint8_t(rad > 255 ? 255 : rad);
            c.angle = uint16_t(atan2f(py, px) / (Pi / 2) * 16384);
            inner[i] = (group == Core || group == Chamber) ? emit : 0;
            outer[i] = (group == Blocks || group == Rim) ? emit : 0;
        }
    }

    // Bloom: a tight glow plus a wide halo, computed once
    const int tight = quad / 22 + 1, wide = quad / 7 + 1;
    memcpy(tmpB, inner, count * sizeof(float));
    blur(inner, tmpA, quad, tight);
    blur(tmpB, tmpA, quad, wide);
    for (size_t i = 0; i < count; ++i) cells[i].bloomInner = uint8_t(clamp01(inner[i] * 0.6f + tmpB[i] * 1.1f) * 255);
    memcpy(tmpB, outer, count * sizeof(float));
    blur(outer, tmpA, quad, tight);
    blur(tmpB, tmpA, quad, wide);
    for (size_t i = 0; i < count; ++i) cells[i].bloomOuter = uint8_t(clamp01(outer[i] * 0.5f + tmpB[i] * 1.5f) * 255);
    delete[] light;

    delete[] cells_;
    cells_ = cells;
    side_ = side;
    quad_ = uint16_t(quad);
    phase_ = Phase::Off;
    surging_ = false;
    setLight(0, 0);
    return true;
}

// ------------------------------------------------------------------- state

void Reactor::setLight(float x, float y) {
    x = x < -1 ? -1 : (x > 1 ? 1 : x);
    y = y < -1 ? -1 : (y > 1 ? 1 : y);
    float l[3] = {-0.45f + 0.65f * x, -0.55f + 0.65f * y, 0.75f};
    float len = sqrtf(l[0] * l[0] + l[1] * l[1] + l[2] * l[2]);
    for (int i = 0; i < 3; ++i) light_[i] = l[i] / len;
    // Blinn half vector between the light and the viewer (0, 0, 1)
    float h[3] = {light_[0], light_[1], light_[2] + 1};
    len = sqrtf(h[0] * h[0] + h[1] * h[1] + h[2] * h[2]);
    for (int i = 0; i < 3; ++i) half_[i] = h[i] / len;
}

void Reactor::powerOn(uint32_t nowMs) {
    if (phase_ != Phase::Off) return;
    phase_ = Phase::Ignition;
    phaseStartMs_ = nowMs;
    surging_ = false;
}

void Reactor::powerOff(uint32_t nowMs) {
    if (phase_ != Phase::Online) return;
    phase_ = Phase::Shutdown;
    phaseStartMs_ = nowMs;
    surging_ = false;
}

void Reactor::surge(uint32_t nowMs) {
    // Let a running surge finish instead of restarting it: the brightness would jump.
    if (phase_ != Phase::Online || surging_) return;
    surging_ = true;
    surgeStartMs_ = nowMs;
}

void Reactor::update(uint32_t nowMs) {
    const uint32_t age = nowMs - phaseStartMs_;
    if (phase_ == Phase::Ignition && age >= IgnitionMs) {
        phase_ = Phase::Online;
    } else if (phase_ == Phase::Shutdown && age >= ShutdownMs) {
        phase_ = Phase::Off;
    }
    progress_ = phase_ == Phase::Ignition ? age / float(IgnitionMs)
              : phase_ == Phase::Shutdown ? age / float(ShutdownMs)
              : phase_ == Phase::Online ? 1.0f : 0.0f;
    if (surging_ && nowMs - surgeStartMs_ >= SurgeMs) surging_ = false;
}

void Reactor::computeLevels(uint32_t nowMs) {
    const float t = (nowMs - phaseStartMs_) / 1000.0f;
    boost_ = 0;
    shockRadius_ = -1;
    switch (phase_) {
    case Phase::Off:
        core_ = chamber_ = rim_ = 0;
        for (float& b : block_) b = 0;
        break;
    case Phase::Ignition: {
        // Core strikes first, then the chamber, then the blocks one by one clockwise,
        // and a final pulse when the reactor locks in.
        core_ = strike(t, 0.15f, 0.9f, 1);
        chamber_ = strike(t, 0.95f, 0.45f, 2);
        for (int k = 0; k < Sectors; ++k) block_[k] = ignite(t, 1.45f + 0.12f * k);
        rim_ = smoothstep(2.7f, 3.0f, t);
        const float lock = (t - 3.0f) / 0.6f;
        if (lock > 0 && lock < 1) {
            boost_ = 0.7f * sinf(Pi * lock) * sinf(Pi * lock);
            shockRadius_ = 0.2f + 1.0f * lock;
            shockPower_ = 1 - lock;
        }
        break;
    }
    case Phase::Online: {
        core_ = chamber_ = rim_ = 1;
        for (float& b : block_) b = 1;
        if (surging_) {
            const float k = (nowMs - surgeStartMs_) / float(SurgeMs);
            boost_ = 0.65f * sinf(Pi * k) * sinf(Pi * k);
            shockRadius_ = 0.2f + 1.1f * k;
            shockPower_ = 1.3f * (1 - k);
        }
        break;
    }
    case Phase::Shutdown: {
        // Blocks go out counterclockwise, then the chamber; the core flickers and fades last.
        for (int k = 0; k < Sectors; ++k) {
            const float start = 0.1f + 0.06f * (Sectors - 1 - k);
            block_[k] = 1 - smoothstep(start, start + 0.18f, t);
        }
        rim_ = 1 - smoothstep(0, 0.3f, t);
        chamber_ = 1 - smoothstep(0.75f, 1.05f, t);
        const float flicker = t > 1.0f && t < 1.4f && noise(uint32_t(t * 1000) / 40 + 99) < 0.4f ? 0.3f : 1;
        core_ = (1 - 0.6f * smoothstep(0.5f, 1.0f, t)) * (1 - smoothstep(1.35f, 1.9f, t)) * flicker;
        break;
    }
    }
    if (lowPower_ && phase_ != Phase::Off) {
        // Running on fumes: dimmer, with short brownouts every few seconds
        const float dip = noise(nowMs / 120 + 7) < 0.06f ? 0.35f : 1.0f;
        const float k = 0.7f * dip;
        core_ *= k; chamber_ *= k; rim_ *= k;
        for (float& b : block_) b *= k;
    }
}

// ------------------------------------------------------------------- drawing

void Reactor::render(uint16_t* dst, size_t stride, uint32_t nowMs) {
    if (!cells_ || !dst) return;
    update(nowMs);
    computeLevels(nowMs);

    // Idle animation, shared by every phase so ignition flows into it without a jump
    const uint32_t loop = nowMs % LoopMs;
    const float phase = loop / float(LoopMs);
    const float breathe = 0.93f + 0.07f * cosf(phase * 2 * Tau);    // every 3 s
    const int travel = int(phase * 512) & 255;                      // outer sweep: 3 s per turn
    const int counter = int(phase * 768) & 255;                     // chamber: 2 s per turn
    const int ripple = int(phase * 1536) & 255;                     // core: 1 s per ripple

    // Small lookup tables keep the per-pixel work to multiplications
    float wave[256], energy[256], spec[64], shock[256];
    for (int i = 0; i < 256; ++i) {
        wave[i] = 0.5f + 0.5f * cosf(i * Tau / 256);
        const float w2 = wave[i] * wave[i], w4 = w2 * w2;
        energy[i] = w4 * w4;
    }
    for (int i = 0; i < 64; ++i) spec[i] = powf(i / 63.0f, 28);
    for (int i = 0; i < 256; ++i) {
        const float d = (i / float(RadiusScale) - shockRadius_) / 0.07f;
        shock[i] = shockRadius_ < 0 ? 0 : shockPower_ * expf(-d * d);
    }

    float blocks[Sectors];
    float ringAverage = 0;
    for (int k = 0; k < Sectors; ++k) {
        blocks[k] = block_[k] * breathe + boost_;
        ringAverage += block_[k] / Sectors;
    }
    const float core = core_ * breathe + boost_ * 1.2f;
    const float chamber = chamber_ * breathe + boost_;
    const float rim = rim_ * breathe + boost_;
    output_ = (core_ * 0.3f + chamber_ * 0.2f + ringAverage * 0.5f) * breathe + boost_;

    const Color tint = tint_;
    // Ambient light falls when the reactor is off, so the hardware is still visible but dim
    const float ambient = 0.06f;
    const float first = side_ / 2;

    for (int qy = 0; qy < quad_; ++qy) {
        for (int qx = 0; qx < quad_; ++qx) {
            const Cell& c = cells_[size_t(qy) * quad_ + qx];
            const float ar = c.albedo[0] / 255.0f, ag = c.albedo[1] / 255.0f, ab = c.albedo[2] / 255.0f;
            const float nx = c.nx / 127.0f, ny = c.ny / 127.0f, nz = c.nz / 255.0f;
            const float gloss = c.gloss / 255.0f, emit = c.emit / 255.0f;
            const float bloomIn = c.bloomInner / 255.0f, bloomOut = c.bloomOuter / 255.0f;

            // Draw the four mirrored copies; on the center row/column some coincide.
            for (int m = 0; m < 4; ++m) {
                const int mx = m & 1, my = m >> 1;
                const int x = mx ? side_ - 1 - (int(first) + qx) : int(first) + qx;
                const int y = my ? side_ - 1 - (int(first) + qy) : int(first) + qy;
                if ((mx && x == int(first) + qx) || (my && y == int(first) + qy)) continue;
                const float sx = mx ? -1.0f : 1.0f, sy = my ? -1.0f : 1.0f;

                // Full angle (0..65535, clockwise from +x on screen) from the quadrant angle
                uint16_t angle = c.angle;
                if (mx && !my) angle = uint16_t(32768 - angle);
                else if (mx && my) angle = uint16_t(32768 + angle);
                else if (!mx && my) angle = uint16_t(65536 - angle);
                // Light block k sits between coil k and coil k + 1, counted clockwise from
                // the top. The bloom blends with the neighbor block to avoid hard wedges.
                const uint32_t pos = uint32_t(uint16_t(angle - 49152)) * Sectors;
                const int sector = int(pos >> 16);
                const float half = (pos & 0xFFFF) / 65536.0f - 0.5f;
                const float side = half < 0 ? -half : half;
                const int neighbor = (sector + (half > 0 ? 1 : Sectors - 1)) % Sectors;
                const float ringGlow = blocks[sector] * (1 - side) + blocks[neighbor] * side;
                const int a8 = angle >> 8;

                // Metal: diffuse + specular from the (tiltable) light
                const float ndl = maxf(0, nx * sx * light_[0] + ny * sy * light_[1] + nz * light_[2]);
                const float ndh = maxf(0, nx * sx * half_[0] + ny * sy * half_[1] + nz * half_[2]);
                const float highlight = gloss * spec[int(ndh * 63)];
                const float shade = ambient + 0.8f * ndl;
                float r = ar * shade + highlight * 0.85f;
                float g = ag * shade + highlight * 0.90f;
                float b = ab * shade + highlight;

                // Light of each group, with its own animation
                float level = 0, white = 0;
                switch (c.group) {
                case Core:
                    level = core * (0.9f + 0.08f * wave[(c.radius * 6 - ripple) & 255]);
                    white = 0.7f;
                    break;
                case Chamber:
                    level = chamber * (0.65f + 0.35f * energy[(a8 + counter) & 255]);
                    white = 0.2f;
                    break;
                case Blocks: {
                    const float e = energy[(a8 - travel) & 255];
                    level = blocks[sector] * (0.7f + 0.45f * e);
                    white = 0.2f + 0.5f * e;
                    break;
                }
                case Rim:
                    level = rim * 0.9f;
                    white = 0.15f;
                    break;
                }
                const float e = emit * level * 1.45f;
                const float glow = bloomIn * core * 0.7f + bloomOut * ringGlow * 0.6f;
                const float wave2 = shock[c.radius];

                // Reactor light reflected by the metal, emitted light, bloom and the shockwave
                const float lit = glow * 0.9f + wave2 * 0.5f;
                r += ar * lit * tint.r + e * (tint.r + (1 - tint.r) * white) + (glow + wave2) * tint.r * 0.5f;
                g += ag * lit * tint.g + e * (tint.g + (1 - tint.g) * white) + (glow + wave2) * tint.g * 0.5f;
                b += ab * lit * tint.b + e * (tint.b + (1 - tint.b) * white) + (glow + wave2) * tint.b * 0.5f;
                dst[size_t(y) * stride + x] = rgb565(r, g, b);
            }
        }
    }
}

}  // namespace arc
