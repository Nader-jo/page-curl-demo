#include "renderer.h"
#include "polygon.h"
#include "curl_engine.h"
#include <string.h>

// drawPage: fill background, draw centered title and page number.
void drawPage(int idx)
{
    const Page &p = PAGES[idx % PAGE_COUNT];
    cv->fillScreen(p.bgColor);
    cv->setTextColor(p.textColor);
    cv->setTextSize(3);
    int tw = (int)strlen(p.title) * 6 * 3;
    cv->setCursor((SCREEN_W - tw) / 2, SCREEN_H / 2 - 12);
    cv->print(p.title);

    char buf[16];
    snprintf(buf, sizeof(buf), "%d/%d", idx + 1, PAGE_COUNT);
    cv->setTextSize(2);
    int nw = (int)strlen(buf) * 6 * 2;
    cv->setCursor((SCREEN_W - nw) / 2, SCREEN_H - 40);
    cv->print(buf);
}

// drawCreaseEffects: shadow lines on the next-page side, highlight on current-page side.
void drawCreaseEffects(Vec2 normal, float c, const Page &next, const Page &current)
{
    Vec2 pts[4], unitN;
    int  count;
    if (!getCreaseLine(normal, c, pts, count, unitN)) return;

    // Shadow
    uint16_t dark = blend565(next.bgColor, RGB565_BLACK, 115);
    uint16_t soft = blend565(next.bgColor, RGB565_BLACK, 55);
    for (int off = 6; off >= 2; --off) {
        Vec2 a = v2add(pts[0], v2mul(unitN, (float)off));
        Vec2 b = v2add(pts[1], v2mul(unitN, (float)off));
        cv->drawLine((int)lroundf(a.x), (int)lroundf(a.y),
                     (int)lroundf(b.x), (int)lroundf(b.y),
                     off >= 4 ? soft : dark);
    }

    // Highlight
    uint16_t hl = blend565(current.foldColor, RGB565_WHITE, 105);
    Vec2 a = v2sub(pts[0], unitN);
    Vec2 b = v2sub(pts[1], unitN);
    cv->drawLine((int)lroundf(a.x), (int)lroundf(a.y),
                 (int)lroundf(b.x), (int)lroundf(b.y), hl);
}

// renderFrame: compose the full scene and push to display in one SPI transfer.
void renderFrame()
{
    if (curl.state == CurlState::Idle || curl.corner == CurlCorner::None) {
        drawPage(curl.currentPage);
    } else {
        Vec2 origin  = getCurlOrigin(curl.corner, curl.anchorY);
        Vec2 dragged = v2(curl.dragX, curl.dragY);
        Vec2 normal  = v2sub(origin, dragged);
        float nLenSq = v2lenSq(normal);

        if (nLenSq < 0.25f) {
            drawPage(curl.currentPage);
        } else {
            // The crease line: dot(normal, p) = 0.5*(|origin|² - |dragged|²)
            float c = 0.5f * (v2dot(origin, origin) - v2dot(dragged, dragged));

            Polygon screen = {{{0,0},{SCREEN_W-1,0},{SCREEN_W-1,SCREEN_H-1},{0,SCREEN_H-1}}, 4};
            Polygon lifted  = clipHalfPlane(screen, normal, c, true);

            drawPage(curl.currentPage);

            const Page &next = PAGES[curl.nextPage % PAGE_COUNT];
            const Page &cur  = PAGES[curl.currentPage % PAGE_COUNT];

            // Show next page color in the lifted region.
            fillConvex(cv, lifted, next.bgColor);

            // Reflect lifted region across the crease → folded-back paper.
            Polygon folded;
            folded.n = lifted.n;
            for (int i = 0; i < lifted.n; ++i)
                folded.pts[i] = reflect(lifted.pts[i], normal, c, nLenSq);
            folded = clipToScreen(folded, SCREEN_W, SCREEN_H);

            drawCreaseEffects(normal, c, next, cur);
            fillConvex(cv, folded, cur.foldColor);
        }
    }

    // Flush entire framebuffer to display in one SPI transfer.
    gfx->draw16bitRGBBitmap(0, 0, (uint16_t *)cv->getFramebuffer(), SCREEN_W, SCREEN_H);
}
