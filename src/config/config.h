#pragma once

#include <Arduino.h>
#include <Arduino_GFX_Library.h>

// ============================================================================
//  Hardware — ESP32-S3 Touch LCD 1.47" (Waveshare)
// ============================================================================

// Display
#define PIN_LCD_CS 21
#define PIN_LCD_DC 45
#define PIN_LCD_RST 47   // RST pin passed to Arduino_ST7789 constructor
#define PIN_LCD_SCK 38
#define PIN_LCD_MOSI 39
#define PIN_LCD_BL 46
#define PIN_LCD_HW_RST 40  // Hardware reset pin (active low)

// Touch (AXS5106L over I2C)
#define PIN_TOUCH_SDA 42
#define PIN_TOUCH_SCL 41
#define PIN_TOUCH_RST 47
#define PIN_TOUCH_INT 48

// Display geometry
#define SCREEN_W 172
#define SCREEN_H 320
#define ROTATION 0 // 0=portrait, 1=landscape, 2=portrait-flip, 3=landscape-flip

// ============================================================================
//  Animation tuning — adjust these to change the feel
// ============================================================================

// How close a touch must be to a screen corner (px) to start a corner curl.
#define CORNER_ZONE 80

// How wide (px) the side-edge capture strip is for middle-edge swipes.
#define EDGE_SWIPE_CAPTURE 48

// Minimum progress (0..1) before a release commits to the page turn.
#define COMMIT_PROGRESS 0.30f

// Minimum flick velocity (px/s) to commit on a quick swipe.
#define MIN_SWIPE_VELOCITY 300

// Spring animation speed (0..1).  0.05 = soft  |  0.15 = snappy
#define AUTO_ANIM_SPEED 0.10f

// ============================================================================
//  Pages — add, remove, or recolor to customise
// ============================================================================

#define PAGE_COUNT 10

struct Page
{
    uint16_t bgColor;
    uint16_t textColor;
    uint16_t foldColor; // Color of the paper back showing when folded
    const char *title;
};

static const Page PAGES[PAGE_COUNT] = {
    {RGB565( 30, 100, 230), RGB565(255, 255, 255), RGB565(200, 200, 220), "BLUE"},
    {RGB565(240, 120,  30), RGB565(255, 255, 255), RGB565(240, 220, 200), "ORANGE"},
    {RGB565( 30, 180,  90), RGB565(255, 255, 255), RGB565(200, 230, 210), "GREEN"},
    {RGB565(130,  70, 220), RGB565(255, 255, 255), RGB565(210, 200, 230), "PURPLE"},
    {RGB565(220,  60,  70), RGB565(255, 255, 255), RGB565(230, 200, 200), "RED"},
    {RGB565(  0, 170, 170), RGB565(255, 255, 255), RGB565(200, 225, 225), "TEAL"},
    {RGB565(230, 200,  40), RGB565( 30,  30,  30), RGB565(230, 230, 180), "YELLOW"},
    {RGB565(  0,  80, 150), RGB565(255, 255, 255), RGB565(180, 200, 220), "NAVY"},
    {RGB565(200, 100, 160), RGB565(255, 255, 255), RGB565(230, 210, 220), "PINK"},
    {RGB565( 80,  80,  80), RGB565(255, 255, 255), RGB565(180, 180, 180), "GRAY"},
};
