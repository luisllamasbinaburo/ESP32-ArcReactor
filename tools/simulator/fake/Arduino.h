// Minimal Arduino API for the PC simulator: time only moves when the simulator says so,
// so every run produces exactly the same frames.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>

inline uint32_t g_simMillis = 0;

inline void SimAdvance(uint32_t ms) { g_simMillis += ms; }
inline uint32_t millis() { return g_simMillis; }
inline void delay(uint32_t ms) { SimAdvance(ms); }
