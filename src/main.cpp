/*
 * Page-Curl Demo for ESP32-S3 Touch LCD 1.47"
 *
 * Simulates a realistic page-turning animation driven by touch gestures.
 * Supports corner curls and edge swipes.
 *
 * Hardware: Waveshare ESP32-S3 Touch LCD 1.47"  (172x320, ST7789/JD9853)
 * Library:  Arduino_GFX (via PlatformIO)
 * Touch:    AXS5106L over I2C
 *
 * All rendering goes to an off-screen canvas and is pushed to the display
 * in a single SPI transfer to avoid flicker.
 */

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include "esp_lcd_touch_axs5106l.h"
#include "config.h"
#include "curl_engine.h"
#include "renderer.h"

// ============================================================================
//  Hardware globals
// ============================================================================

Arduino_DataBus *bus = new Arduino_ESP32SPI(PIN_LCD_DC, PIN_LCD_CS, PIN_LCD_SCK, PIN_LCD_MOSI);
Arduino_GFX *gfx = new Arduino_ST7789(
    bus, PIN_LCD_RST, 0 /* IPS */, false,
    SCREEN_W, SCREEN_H,
    34, 0, 34, 0);

// Off-screen canvas - defined here, declared extern in renderer.h
Arduino_Canvas *cv = nullptr;

// ============================================================================
//  JD9853 panel register init (Waveshare 1.47" specific)
// ============================================================================

static void lcd_reg_init()
{
    static const uint8_t ops[] = {
        BEGIN_WRITE, WRITE_COMMAND_8, 0x11, END_WRITE, DELAY, 120,
        BEGIN_WRITE,
        WRITE_C8_D16, 0xDF, 0x98, 0x53, WRITE_C8_D8, 0xB2, 0x23,
        WRITE_COMMAND_8, 0xB7, WRITE_BYTES, 4, 0x00, 0x47, 0x00, 0x6F,
        WRITE_COMMAND_8, 0xBB, WRITE_BYTES, 6, 0x1C, 0x1A, 0x55, 0x73, 0x63, 0xF0,
        WRITE_C8_D16, 0xC0, 0x44, 0xA4, WRITE_C8_D8, 0xC1, 0x16,
        WRITE_COMMAND_8, 0xC3, WRITE_BYTES, 8, 0x7D, 0x07, 0x14, 0x06, 0xCF, 0x71, 0x72, 0x77,
        WRITE_COMMAND_8, 0xC4, WRITE_BYTES, 12, 0x00, 0x00, 0xA0, 0x79, 0x0B, 0x0A, 0x16, 0x79, 0x0B, 0x0A, 0x16, 0x82,
        WRITE_COMMAND_8, 0xC8, WRITE_BYTES, 32,
        0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
        0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
        WRITE_COMMAND_8, 0xD0, WRITE_BYTES, 5, 0x04, 0x06, 0x6B, 0x0F, 0x00,
        WRITE_C8_D16, 0xD7, 0x00, 0x30, WRITE_C8_D8, 0xE6, 0x14, WRITE_C8_D8, 0xDE, 0x01,
        WRITE_COMMAND_8, 0xB7, WRITE_BYTES, 5, 0x03, 0x13, 0xEF, 0x35, 0x35,
        WRITE_COMMAND_8, 0xC1, WRITE_BYTES, 3, 0x14, 0x15, 0xC0,
        WRITE_C8_D16, 0xC2, 0x06, 0x3A, WRITE_C8_D16, 0xC4, 0x72, 0x12,
        WRITE_C8_D8, 0xBE, 0x00, WRITE_C8_D8, 0xDE, 0x02,
        WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x00, 0x02, 0x00,
        WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x01, 0x02, 0x00,
        WRITE_C8_D8, 0xDE, 0x00, WRITE_C8_D8, 0x35, 0x00, WRITE_C8_D8, 0x3A, 0x05,
        WRITE_COMMAND_8, 0x2A, WRITE_BYTES, 4, 0x00, 0x22, 0x00, 0xCD,
        WRITE_COMMAND_8, 0x2B, WRITE_BYTES, 4, 0x00, 0x00, 0x01, 0x3F,
        WRITE_C8_D8, 0xDE, 0x02,
        WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x00, 0x02, 0x00,
        WRITE_C8_D8, 0xDE, 0x00, WRITE_C8_D8, 0x36, 0x00, WRITE_COMMAND_8, 0x21,
        END_WRITE, DELAY, 10,
        BEGIN_WRITE, WRITE_COMMAND_8, 0x29, END_WRITE};
    bus->batchOperation(ops, sizeof(ops));
}

// ============================================================================
//  Touch polling
// ============================================================================

static void pollTouch()
{
    static bool wasPressed = false;
    bsp_touch_read();
    touch_data_t td;
    bool pressed = bsp_touch_get_coordinates(&td);
    uint32_t now = millis();

    if (pressed && !wasPressed)
        onTouchDown(td.coords[0].x, td.coords[0].y, now);
    else if (pressed && wasPressed)
        onTouchMove(td.coords[0].x, td.coords[0].y, now);
    else if (!pressed && wasPressed)
        onTouchUp(now);

    wasPressed = pressed;
}

// ============================================================================
//  Arduino entry points
// ============================================================================

void setup()
{
    Serial.begin(115200);
    Serial.println("Page Curl Demo - ESP32-S3 Touch LCD 1.47");

    // Hardware reset — matches the Arduino example exactly
    pinMode(PIN_LCD_HW_RST, OUTPUT);
    digitalWrite(PIN_LCD_HW_RST, 0);
    delay(10);
    digitalWrite(PIN_LCD_HW_RST, 1);
    
    // Display
    gfx->begin();
    lcd_reg_init();
    gfx->setRotation(ROTATION);
    gfx->fillScreen(RGB565_BLACK);
    pinMode(PIN_LCD_BL, OUTPUT);
    digitalWrite(PIN_LCD_BL, HIGH);

    // Touch
    Wire.begin(PIN_TOUCH_SDA, PIN_TOUCH_SCL);
    bsp_touch_init(&Wire, PIN_TOUCH_RST, PIN_TOUCH_INT,
                   gfx->getRotation(), gfx->width(), gfx->height());

    // Off-screen canvas for flicker-free rendering
    cv = new Arduino_Canvas(SCREEN_W, SCREEN_H, gfx, 0, 0, 0);
    cv->begin(GFX_SKIP_OUTPUT_BEGIN);

    needsRedraw = true;
}

void loop()
{
    pollTouch();
    updateAnimation();
    if (needsRedraw)
    {
        renderFrame();
        needsRedraw = false;
    }
}
