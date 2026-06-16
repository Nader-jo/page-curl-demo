#pragma once

#include <Arduino_GFX_Library.h>
#include "math_utils.h"
#include "config.h"

// The off-screen canvas and display — defined in main.cpp.
extern Arduino_Canvas *cv;
extern Arduino_GFX *gfx;

// Draw a full page (background + title + page number) onto the canvas.
void drawPage(int idx);

// Draw crease shadow and highlight lines along the fold.
void drawCreaseEffects(Vec2 normal, float c, const Page &next, const Page &current);

// Compose one complete frame and flush to the display.
void renderFrame();
