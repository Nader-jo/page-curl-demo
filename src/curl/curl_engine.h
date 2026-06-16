#pragma once

#include "math_utils.h"
#include "config.h"

// Which corners/edges can initiate a curl.
enum class CurlCorner
{
    None,
    TopLeft,
    BottomLeft,
    TopRight,
    BottomRight, // Corner curls
    MiddleLeft,
    MiddleRight // Edge swipes
};

enum class CurlState
{
    Idle,
    Tracking,
    SettlingForward,
    SettlingBack
};

// All mutable state for the page-curl animation.
struct Curl
{
    CurlState state = CurlState::Idle;
    CurlCorner corner = CurlCorner::None;
    int currentPage = 0;
    int nextPage = 1;

    // Drag tracking
    float dragX = 0, dragY = 0;
    float anchorY = 0; // Y-locked position for middle-edge swipes
    float startX = 0, startY = 0;
    float offsetX = 0, offsetY = 0;
    float lastX = 0, lastY = 0;
    uint32_t lastMs = 0;
    float velX = 0, velY = 0;

    // Settle animation
    float animVX = 0, animVY = 0;
    uint32_t animMs = 0;
    uint32_t settleMs = 0;
    float progress = 0.0f;
};

// Global curl instance and redraw flag (defined in curl_engine.cpp).
extern Curl curl;
extern bool needsRedraw;

// Geometry helpers.
bool isFromLeft(CurlCorner c);
bool isMiddleEdge(CurlCorner c);
Vec2 getCurlOrigin(CurlCorner corner, float anchorY);
CurlCorner hitTest(int x, int y);
Vec2 constrainDrag(Vec2 point, CurlCorner corner, float anchorY);
float computeProgress(CurlCorner corner, float dragX, float anchorY);
Vec2 reflect(Vec2 p, Vec2 normal, float c, float nLenSq);
bool getCreaseLine(Vec2 normal, float c, Vec2 (&out)[4], int &count, Vec2 &unitN);

// Touch event handlers.
void onTouchDown(int x, int y, uint32_t now);
void onTouchMove(int x, int y, uint32_t now);
void onTouchUp(uint32_t now);

// Call each frame to advance the settle animation.
void updateAnimation();
