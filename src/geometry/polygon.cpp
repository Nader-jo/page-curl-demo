#include "polygon.h"

Polygon clipHalfPlane(const Polygon &in, Vec2 normal, float c, bool keepPositive)
{
    Polygon out;
    if (in.n == 0)
        return out;

    auto sd = [&](Vec2 p)
    { return v2dot(normal, p) - c; };
    auto inside = [&](float d)
    { return keepPositive ? d >= -0.001f : d <= 0.001f; };

    Vec2 prev = in.pts[in.n - 1];
    float prevD = sd(prev);
    bool prevIn = inside(prevD);

    for (int i = 0; i < in.n; ++i)
    {
        Vec2 cur = in.pts[i];
        float curD = sd(cur);
        bool curIn = inside(curD);

        if (curIn != prevIn && out.n < 16)
        {
            float den = prevD - curD;
            if (fabsf(den) > 1e-5f)
            {
                float t = prevD / den;
                out.pts[out.n++] = v2(prev.x + (cur.x - prev.x) * t,
                                      prev.y + (cur.y - prev.y) * t);
            }
        }
        if (curIn && out.n < 16)
            out.pts[out.n++] = cur;

        prev = cur;
        prevD = curD;
        prevIn = curIn;
    }
    return out;
}

Polygon clipToScreen(const Polygon &in, int w, int h)
{
    Polygon p = in;
    p = clipHalfPlane(p, v2(1, 0), 0, true);            // left
    p = clipHalfPlane(p, v2(-1, 0), -(w - 1.0f), true); // right
    p = clipHalfPlane(p, v2(0, 1), 0, true);            // top
    p = clipHalfPlane(p, v2(0, -1), -(h - 1.0f), true); // bottom
    return p;
}

void fillConvex(Arduino_Canvas *cv, const Polygon &p, uint16_t color)
{
    if (p.n < 3)
        return;
    int x0 = (int)lroundf(p.pts[0].x), y0 = (int)lroundf(p.pts[0].y);
    for (int i = 1; i < p.n - 1; ++i)
        cv->fillTriangle(x0, y0,
                         (int)lroundf(p.pts[i].x), (int)lroundf(p.pts[i].y),
                         (int)lroundf(p.pts[i + 1].x), (int)lroundf(p.pts[i + 1].y),
                         color);
}
