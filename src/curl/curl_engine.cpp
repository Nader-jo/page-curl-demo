#include "curl_engine.h"

Curl curl;
bool needsRedraw = false;

// ============================================================================
//  Geometry helpers
// ============================================================================

bool isFromLeft(CurlCorner c)
{
    return c == CurlCorner::TopLeft || c == CurlCorner::BottomLeft || c == CurlCorner::MiddleLeft;
}

bool isMiddleEdge(CurlCorner c)
{
    return c == CurlCorner::MiddleLeft || c == CurlCorner::MiddleRight;
}

Vec2 getCurlOrigin(CurlCorner corner, float anchorY)
{
    if (corner == CurlCorner::MiddleLeft)
        return v2(0, anchorY);
    if (corner == CurlCorner::MiddleRight)
        return v2(SCREEN_W - 1, anchorY);
    bool left = isFromLeft(corner);
    bool top = (corner == CurlCorner::TopLeft || corner == CurlCorner::TopRight);
    return v2(left ? 0.0f : (float)(SCREEN_W - 1), top ? 0.0f : (float)(SCREEN_H - 1));
}

CurlCorner hitTest(int x, int y)
{
    if (x < CORNER_ZONE && y < CORNER_ZONE)
        return CurlCorner::TopLeft;
    if (x < CORNER_ZONE && y >= SCREEN_H - CORNER_ZONE)
        return CurlCorner::BottomLeft;
    if (x >= SCREEN_W - CORNER_ZONE && y < CORNER_ZONE)
        return CurlCorner::TopRight;
    if (x >= SCREEN_W - CORNER_ZONE && y >= SCREEN_H - CORNER_ZONE)
        return CurlCorner::BottomRight;
    if (x <= EDGE_SWIPE_CAPTURE && y >= CORNER_ZONE && y < SCREEN_H - CORNER_ZONE)
        return CurlCorner::MiddleLeft;
    if (x >= SCREEN_W - 1 - EDGE_SWIPE_CAPTURE && y >= CORNER_ZONE && y < SCREEN_H - CORNER_ZONE)
        return CurlCorner::MiddleRight;
    return CurlCorner::None;
}

// Constrain the dragged edge-point so the virtual paper does not stretch.
Vec2 constrainDrag(Vec2 point, CurlCorner corner, float anchorY)
{
    Vec2 origin = getCurlOrigin(corner, anchorY);
    bool fromLeft = isFromLeft(corner);

    if (fromLeft ? point.x < origin.x : point.x > origin.x)
        point.x = origin.x;
    point.y = clampf(point.y, -(float)SCREEN_H, 2.0f * (SCREEN_H - 1));

    float fixedX = fromLeft ? (float)(SCREEN_W - 1) : 0.0f;
    Vec2 fixedT = v2(fixedX, 0);
    Vec2 fixedB = v2(fixedX, SCREEN_H - 1);
    float rT = v2len(v2sub(origin, fixedT));
    float rB = v2len(v2sub(origin, fixedB));

    for (int pass = 0; pass < 2; ++pass)
    {
        auto constrainCircle = [&](Vec2 center, float r)
        {
            Vec2 d = v2sub(point, center);
            float d2 = v2lenSq(d), r2 = r * r;
            if (d2 > r2 && d2 > 1e-4f)
                point = v2add(center, v2mul(d, r / sqrtf(d2)));
        };
        if (origin.y <= (SCREEN_H - 1) * 0.5f)
        {
            constrainCircle(fixedT, rT);
            constrainCircle(fixedB, rB);
        }
        else
        {
            constrainCircle(fixedB, rB);
            constrainCircle(fixedT, rT);
        }
    }
    return point;
}

float computeProgress(CurlCorner corner, float dragX, float anchorY)
{
    Vec2 origin = getCurlOrigin(corner, anchorY);
    float dist = isFromLeft(corner) ? dragX - origin.x : origin.x - dragX;
    float scale = isMiddleEdge(corner) ? SCREEN_W * 0.5f : (float)(SCREEN_W - 1);
    return clampf(dist / scale, 0.0f, 1.0f);
}

Vec2 reflect(Vec2 p, Vec2 normal, float c, float nLenSq)
{
    float s = 2.0f * (v2dot(normal, p) - c) / nLenSq;
    return v2sub(p, v2mul(normal, s));
}

// Find where the crease line intersects the screen edges.
bool getCreaseLine(Vec2 normal, float c, Vec2 (&out)[4], int &count, Vec2 &unitN)
{
    count = 0;
    float maxX = SCREEN_W - 1.0f, maxY = SCREEN_H - 1.0f;

    auto tryAdd = [&](Vec2 p)
    {
        if (p.x >= 0 && p.x <= maxX && p.y >= 0 && p.y <= maxY)
        {
            for (int j = 0; j < count; ++j)
                if (fabsf(out[j].x - p.x) + fabsf(out[j].y - p.y) < 1.0f)
                    return;
            if (count < 4)
                out[count++] = p;
        }
    };
    if (fabsf(normal.y) > 1e-4f)
    {
        tryAdd(v2(0, c / normal.y));
        tryAdd(v2(maxX, (c - normal.x * maxX) / normal.y));
    }
    if (fabsf(normal.x) > 1e-4f)
    {
        tryAdd(v2(c / normal.x, 0));
        tryAdd(v2((c - normal.y * maxY) / normal.x, maxY));
    }
    float nLen = v2len(normal);
    if (count < 2 || nLen < 1e-4f)
        return false;
    unitN = v2mul(normal, 1.0f / nLen);
    return true;
}

// ============================================================================
//  Touch event handlers
// ============================================================================

static void beginCurl(CurlCorner corner, int tx, int ty, uint32_t now)
{
    curl.state = CurlState::Tracking;
    curl.corner = corner;

    if (isMiddleEdge(corner))
        curl.anchorY = clampf((float)ty, 0, SCREEN_H - 1);

    Vec2 origin = getCurlOrigin(corner, curl.anchorY);
    curl.startX = (float)tx;
    curl.startY = (float)ty;
    curl.offsetX = origin.x - (float)tx;
    curl.offsetY = origin.y - (float)ty;
    curl.dragX = origin.x;
    curl.dragY = origin.y;
    curl.lastX = (float)tx;
    curl.lastY = (float)ty;
    curl.lastMs = now;
    curl.velX = curl.velY = 0;
    curl.animVX = curl.animVY = 0;

    curl.nextPage = isFromLeft(corner)
                        ? (curl.currentPage - 1 + PAGE_COUNT) % PAGE_COUNT
                        : (curl.currentPage + 1) % PAGE_COUNT;

    curl.progress = 0;
    needsRedraw = true;
}

static void updateCurl(int x, int y, uint32_t now)
{
    uint32_t dtMs = now - curl.lastMs;
    if (dtMs < 1)
        dtMs = 1;
    if (dtMs > 50)
        dtMs = 50;
    float dt = (float)dtMs * 0.001f;

    float mvx = ((float)x - curl.lastX) / dt;
    float mvy = ((float)y - curl.lastY) / dt;
    curl.velX = curl.velX * 0.65f + mvx * 0.35f;
    curl.velY = curl.velY * 0.65f + mvy * 0.35f;

    Vec2 desired = v2((float)x + curl.offsetX, (float)y + curl.offsetY);
    desired = constrainDrag(desired, curl.corner, curl.anchorY);
    curl.dragX = desired.x;
    curl.dragY = desired.y;
    curl.lastX = (float)x;
    curl.lastY = (float)y;
    curl.lastMs = now;

    curl.progress = computeProgress(curl.corner, curl.dragX, curl.anchorY);
    needsRedraw = true;
}

void onTouchDown(int x, int y, uint32_t now)
{
    if (curl.state != CurlState::Idle)
        return;
    x = clampi(x, 0, SCREEN_W - 1);
    y = clampi(y, 0, SCREEN_H - 1);

    CurlCorner c = hitTest(x, y);
    if (c != CurlCorner::None)
        beginCurl(c, x, y, now);
}

void onTouchMove(int x, int y, uint32_t now)
{
    if (curl.state != CurlState::Tracking)
        return;
    x = clampi(x, 0, SCREEN_W - 1);
    y = clampi(y, 0, SCREEN_H - 1);

    // Middle-edge swipes are horizontal only - lock Y to avoid jitter.
    if (isMiddleEdge(curl.corner))
        y = (int)lroundf(curl.startY);

    updateCurl(x, y, now);
}

void onTouchUp(uint32_t now)
{
    if (curl.state != CurlState::Tracking)
        return;

    bool draggedFar = curl.progress > COMMIT_PROGRESS;
    bool fromLeft = isFromLeft(curl.corner);

    bool swipedInward = fromLeft ? curl.velX > MIN_SWIPE_VELOCITY
                                 : curl.velX < -MIN_SWIPE_VELOCITY;
    bool swipedOutward = fromLeft ? curl.velX < -MIN_SWIPE_VELOCITY
                                  : curl.velX > MIN_SWIPE_VELOCITY;

    bool reachedMiddle = false;
    if (isMiddleEdge(curl.corner))
        reachedMiddle = fromLeft ? curl.lastX >= SCREEN_W * 0.45f
                                 : curl.lastX <= SCREEN_W * 0.55f;

    bool commit = !swipedOutward && (draggedFar || reachedMiddle || swipedInward);

    curl.state = commit ? CurlState::SettlingForward : CurlState::SettlingBack;
    curl.animVX = curl.velX;
    curl.animVY = curl.velY;
    curl.animMs = now;
    curl.settleMs = now;
    needsRedraw = true;
}

// ============================================================================
//  Settle animation (critically-damped spring)
// ============================================================================

void updateAnimation()
{
    if (curl.state != CurlState::SettlingForward && curl.state != CurlState::SettlingBack)
        return;

    uint32_t now = millis();
    uint32_t dtMs = now - curl.animMs;
    if (dtMs < 1)
        return;
    if (dtMs > 33)
        dtMs = 33;
    curl.animMs = now;
    float dt = (float)dtMs * 0.001f;

    Vec2 origin = getCurlOrigin(curl.corner, curl.anchorY);
    Vec2 target;
    if (curl.state == CurlState::SettlingForward)
    {
        float oppX = isFromLeft(curl.corner) ? (float)(SCREEN_W - 1) : 0.0f;
        target = v2(2.0f * oppX - origin.x, origin.y);
    }
    else
    {
        target = origin;
    }

    float omega = 8.0f + 80.0f * AUTO_ANIM_SPEED;
    float stiffness = omega * omega;
    float damping = 2.0f * omega;

    curl.animVX += (stiffness * (target.x - curl.dragX) - damping * curl.animVX) * dt;
    curl.animVY += (stiffness * (target.y - curl.dragY) - damping * curl.animVY) * dt;
    curl.dragX += curl.animVX * dt;
    curl.dragY += curl.animVY * dt;

    Vec2 c = constrainDrag(v2(curl.dragX, curl.dragY), curl.corner, curl.anchorY);
    curl.dragX = c.x;
    curl.dragY = c.y;
    curl.progress = computeProgress(curl.corner, curl.dragX, curl.anchorY);

    float dx = target.x - curl.dragX, dy = target.y - curl.dragY;
    bool done = (dx * dx + dy * dy < 0.64f &&
                 curl.animVX * curl.animVX + curl.animVY * curl.animVY < 196.0f) ||
                (now - curl.settleMs > 1100);

    if (done)
    {
        if (curl.state == CurlState::SettlingForward)
            curl.currentPage = curl.nextPage;
        curl.state = CurlState::Idle;
        curl.corner = CurlCorner::None;
        curl.progress = 0;
        curl.velX = curl.velY = curl.animVX = curl.animVY = 0;
    }
    needsRedraw = true;
}
