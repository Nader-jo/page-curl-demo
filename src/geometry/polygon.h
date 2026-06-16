#pragma once

#include "math_utils.h"
#include <Arduino_GFX_Library.h>

// Convex polygon with up to 16 vertices, used for fold geometry.
struct Polygon
{
    Vec2 pts[16];
    int n = 0;
};

// Clip a convex polygon to a half-plane using Sutherland-Hodgman.
// keepPositive=true keeps the side where dot(normal, p) >= c.
Polygon clipHalfPlane(const Polygon &in, Vec2 normal, float c, bool keepPositive);

// Clip a polygon to the screen rectangle (0..w-1, 0..h-1).
Polygon clipToScreen(const Polygon &in, int w, int h);

// Draw a filled convex polygon by fan-triangulation onto a canvas.
void fillConvex(Arduino_Canvas *cv, const Polygon &p, uint16_t color);
