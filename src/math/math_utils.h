#pragma once

#include <math.h>
#include <Arduino.h>

// 2D vector used throughout the curl geometry calculations.
struct Vec2
{
    float x, y;
};

static inline Vec2 v2(float x, float y) { return {x, y}; }
static inline Vec2 v2add(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
static inline Vec2 v2sub(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
static inline Vec2 v2mul(Vec2 v, float s) { return {v.x * s, v.y * s}; }
static inline float v2dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
static inline float v2lenSq(Vec2 v) { return v2dot(v, v); }
static inline float v2len(Vec2 v) { return sqrtf(v2lenSq(v)); }

static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi
                                                                                      : v; }
static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi
                                                                              : v; }

// RGB565 alpha blend: amount=0 returns a, amount=255 returns b.
static inline uint16_t blend565(uint16_t a, uint16_t b, uint8_t amount)
{
    uint16_t inv = 255 - amount;
    return (uint16_t)(((((a >> 11) & 0x1F) * inv + ((b >> 11) & 0x1F) * amount) / 255 << 11) |
                      (((((a >> 5) & 0x3F) * inv + ((b >> 5) & 0x3F) * amount) / 255) << 5) |
                      ((((a & 0x1F) * inv + (b & 0x1F) * amount) / 255)));
}
