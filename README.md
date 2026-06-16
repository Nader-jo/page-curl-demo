# Page-Curl Demo - ESP32-S3 Touch LCD 1.47"

A realistic **page-turning animation** for the Waveshare ESP32-S3 Touch LCD 1.47" module. Touch a corner or swipe from an edge to curl and flip through colored pages - just like turning real paper.

Built with [Arduino_GFX](https://github.com/moononournation/Arduino-GFX-Library) and PlatformIO. No LVGL dependency.

<p align="center">
  <img src="resources/ESP32-S3-Touch-LCD-1.47-details-1.jpg" width="480" alt="ESP32-S3 Touch LCD 1.47 board">
</p>

---

## Features

- **Corner curls** - grab any screen corner and drag diagonally to flip
- **Edge swipes** - swipe from the left or right edge for a horizontal page turn
- **Physics-based animation** - spring-damper settle with critically-damped motion
- **Flicker-free rendering** - off-screen canvas flushed to the display in a single SPI transfer
- **Paper-fold geometry** - reflected polygon, crease shadow and highlight effects
- **Configurable** - adjust touch zones, animation speed, commit thresholds, and page colors

---

## Hardware

**Board**: [Waveshare ESP32-S3 Touch LCD 1.47"](https://www.waveshare.com/esp32-s3-touch-lcd-1.47.htm)

| Component | Details |
|-----------|---------|
| Display | 172×320 pixels, ST7789 / JD9853 controller, SPI |
| Touch | AXS5106L capacitive touch, I2C |
| MCU | ESP32-S3 (Xtensa dual-core, 240 MHz) |

### Pin mapping (on-module, do not change)

| Function | GPIO |
|----------|------|
| LCD CS | 21 |
| LCD DC | 45 |
| LCD SCK | 39 |
| LCD MOSI | 38 |
| LCD BL | 46 |
| Touch SDA | 42 |
| Touch SCL | 41 |
| Touch RST | 47 |
| Touch INT | 48 |

---

## Building

### Prerequisites

- [PlatformIO CLI](https://platformio.org/install/cli) (or VS Code + PlatformIO extension)
- Python 3.12+ (Windows users: ensure `python` is on PATH or use `C:\Python312\python.exe -m platformio`)

### Build and flash

```bash
cd page-curl-demo

# Build only
pio run

# Build and upload to connected board
pio run -t upload

# Open serial monitor (115200 baud)
pio device monitor
```

### Pre-built firmware

If you just want to flash without building, grab `firmware.bin` from `.pio/build/esp32s3/` and flash it with `esptool`:

```bash
esptool.py --chip esp32s3 --port COM5 --baud 460800 write_flash 0x0 firmware.bin
```

---

## Project structure

```
page-curl-demo/
├── platformio.ini                 # PlatformIO project config
├── lib/
│   └── esp_lcd_touch_axs5106l/    # Touch driver (I2C, interrupt-driven)
│       ├── esp_lcd_touch_axs5106l.h
│       └── esp_lcd_touch_axs5106l.cpp
└── src/
    ├── main.cpp                   # Hardware init, touch polling, setup/loop
    ├── config/
    │   └── config.h               # Hardware pins, screen size, tuning constants, page data
    ├── math/
    │   └── math_utils.h           # Vec2 struct, clamp, blend helpers (header-only)
    ├── geometry/
    │   ├── polygon.h              # Polygon struct declarations
    │   └── polygon.cpp            # Sutherland-Hodgman clipping, fan-triangulated fill
    ├── curl/
    │   ├── curl_engine.h          # Curl state/enum declarations, geometry function prototypes
    │   └── curl_engine.cpp        # State machine, constraint solver, touch handlers, spring animation
    └── render/
        ├── renderer.h             # Externs for cv/gfx, rendering declarations
        └── renderer.cpp           # Page drawing, crease effects, frame composition
```

### What each module does

| Module | Files | Responsibility |
|--------|-------|----------------|
| `config/` | `config.h` | All user-editable constants: GPIO pins, screen dimensions, animation tuning, page definitions. Start here when adapting to new hardware. |
| `math/` | `math_utils.h` | `Vec2` (2D vector), `clampf`/`clampi`, `blend565` (RGB565 alpha blend). Header-only, no `.cpp`. |
| `geometry/` | `polygon.h/.cpp` | `Polygon` struct, Sutherland-Hodgman half-plane clipping, screen clipping, fan-triangulated fill. |
| `curl/` | `curl_engine.h/.cpp` | `Curl` struct (all mutable state), `CurlCorner`/`CurlState` enums, gesture hit-testing, paper-stretch constraint solver, spring-damper animation, `onTouchDown`/`onTouchMove`/`onTouchUp` handlers. |
| `render/` | `renderer.h/.cpp` | `drawPage` (background + title + page number), `drawCreaseEffects` (shadow/highlight lines), `renderFrame` (composes full scene, flushes to display). |
| (root) | `main.cpp` | SPI bus and display objects, JD9853 register init, `setup()`, `loop()`, touch polling. |

---

## How it works

<p align="center">
  <img src="resources/infographic.png" width="640" alt="Page-curl algorithm infographic">
</p>

### State machine

```
        touch down              release (commit)
  Idle ──────────► Tracking ──────────────────► SettlingForward ──► Idle (next page)
   ▲                  │                              │
   │                  │ release (cancel)             │
   └──────────────────┴──────────────────────► SettlingBack ─────► Idle (same page)
```

### Gesture detection

| Gesture | How it's detected |
|---------|-------------------|
| **Corner curl** | Touch starts within `CORNER_ZONE` px (default 80) of any screen corner |
| **Edge swipe** | Touch starts within `EDGE_SWIPE_CAPTURE` px (default 48) of the left or right edge, outside the corner zones |

### Page-turn commit

A release commits to turning the page when **any** of these are true:
- Drag progress exceeds `COMMIT_PROGRESS` (default 30% of screen width)
- Quick flick velocity exceeds `MIN_SWIPE_VELOCITY` (default 300 px/s) in the inward direction
- For edge swipes: the touch point crossed the screen center

If none are met, the page springs back.

### Fold geometry

The fold line (crease) is the perpendicular bisector of the segment between:
- The **origin** - the fixed screen corner/edge-point
- The **dragged point** - where the user's finger is

The screen is split into two half-planes by this crease:
1. **Near half** - shows the current page (drawn normally)
2. **Far half** - filled with the next page's background color
3. **Reflected region** - the far half reflected across the crease, clipped to the screen, drawn in the paper-back color

Crease shadow and highlight lines are drawn along the fold for realism.

All geometry math lives in `src/curl/curl_engine.cpp` (constraint solver, reflection, crease-line intersection). Polygon clipping and filling is in `src/geometry/polygon.cpp`. Visual effects (shadow/highlight) are in `src/render/renderer.cpp`.

### Settling animation

Uses a **critically-damped spring** system:
```
acceleration = stiffness × (target - position) - damping × velocity
```
Where `stiffness = ω²` and `damping = 2ω`, with `ω = 8 + 80 × AUTO_ANIM_SPEED`.

This produces smooth, natural motion without overshoot.

### Flicker-free rendering

All drawing goes to an off-screen `Arduino_Canvas` (RAM framebuffer). At the end of each frame, `gfx->draw16bitRGBBitmap()` pushes the entire 172×320 buffer to the display in one SPI transfer. The display never sees a partially-drawn frame.

---

## Customization

Everything you might want to tweak lives in `src/config/config.h`:

### Adjust the feel

| Define | Default | Effect |
|--------|---------|--------|
| `CORNER_ZONE` | 80 | Touch radius for corner curls (px). Larger = easier to grab. |
| `EDGE_SWIPE_CAPTURE` | 48 | Width of the edge swipe capture strip (px). |
| `COMMIT_PROGRESS` | 0.30 | Minimum drag distance to commit (0..1 of screen width). |
| `MIN_SWIPE_VELOCITY` | 300 | Flick speed to commit without reaching progress threshold (px/s). |
| `AUTO_ANIM_SPEED` | 0.10 | Spring stiffness (0.05 = soft, 0.15 = snappy). |

### Change pages

Edit the `PAGES` array in `src/config/config.h`. Each entry has:
- `bgColor` - background color (RGB565)
- `textColor` - title text color
- `foldColor` - color of the paper back visible when folded
- `title` - page title string

To add more pages, increase `PAGE_COUNT` and add entries:

```c
#define PAGE_COUNT  7

static const Page PAGES[PAGE_COUNT] = {
    { RGB565( 30, 100, 230), RGB565(255, 255, 255), RGB565(200, 200, 220), "BLUE"   },
    { RGB565(240, 120,  30), RGB565(255, 255, 255), RGB565(240, 220, 200), "ORANGE" },
    // ... add more
};
```

### Adapt to different hardware

1. Update pin defines in `src/config/config.h` to match your board
2. Adjust `SCREEN_W` / `SCREEN_H` for your display resolution
3. Replace `lcd_reg_init()` in `src/main.cpp` with the init sequence for your display controller
4. Swap or remove the touch driver in `lib/` for your touch IC

---

## Dependencies

| Library | Version | Purpose |
|---------|---------|---------|
| [GFX Library for Arduino](https://github.com/moononournation/Arduino-GFX-Library) | ^1.5.9 | Display driver (SPI, Canvas, primitives) |
| [esp_lcd_touch_axs5106l](lib/esp_lcd_touch_axs5106l/) | local | Touch driver for AXS5106L I2C controller |
| [pioarduino platform-espressif32](https://github.com/pioarduino/platform-espressif32) | stable | ESP32 Arduino framework + toolchain |

PlatformIO handles all library dependencies automatically on first build.

---

## Troubleshooting

| Symptom | Fix |
|---------|-----|
| **Black screen** | Check that the board model in `platformio.ini` matches your hardware. Verify `ROTATION` in `src/config/config.h`. |
| **Touch coordinates are swapped** | Change `ROTATION` (0-3) in `src/config/config.h` to match `gfx->setRotation()`. |
| **Build fails with toolchain errors** | Kill all Python processes, delete `~/.platformio/penv/`, and rebuild. |
| **Build fails with Python 3.14** | Use Python 3.12: `C:\Python312\python.exe -m platformio run` |

---

## License

This example code is released into the **public domain** (CC0). Use it however you like.

The touch driver (`esp_lcd_touch_axs5106l`) is derived from Waveshare example code - check their license terms if redistributing.
