// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Two poles driven by left and right; each needle turns to the field, and lengthens with it. The core reddens when it saturates.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "IRON FILINGS ALIGN WITH THE FIELD OF THE CORE" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float lev = f.level(), sat = ramp (p.meters().colourDb.load(), -60.0f, -14.0f), s = std::sin ((float) f.time * 3.0f); const float l = lev * (1.0f - f.balance * 2.0f), r = lev * (1.0f + f.balance * 2.0f); const Pt A (a.getX() + a.getWidth() * 0.36f, a.getCentreY() + 4.0f), B (a.getX() + a.getWidth() * 0.64f, A.y);
        const float d = 13.0f; int row = 0; for (float y = a.getY() + 18.0f; y < a.getBottom(); y += d, ++row) for (float x = a.getX() + (row % 2 ? d * 0.5f : 0.0f) + 4.0f; x < a.getRight(); x += d)
        {
            const float ax = x - A.x, ay = y - A.y, bx = B.x - x, by = B.y - y, da = std::pow (ax * ax + ay * ay + 260.0f, -1.0f), db = std::pow (bx * bx + by * by + 260.0f, -1.0f); const float fx = l * ax * da + r * bx * db, fy = l * ay * da + r * by * db + 0.0012f * s * std::sin (x * 0.02f), m = std::sqrt (fx * fx + fy * fy), w = unit (m * 85.0f); if (m <= 0.0f) { dot (g, { x, y }, 0.8f, scr::dim); continue; }
            const float k = (2.0f + 6.0f * w) / m; line (g, { x - fx * k, y - fy * k }, { x + fx * k, y + fy * k }, 1.0f + 1.1f * w, mix (scr::dim, scr::green, w).withAlpha (0.35f + 0.65f * w));
        }
        for (int k = 0; k < 2; ++k) { const Pt c = k == 0 ? A : B; const Rect q = Rect (34.0f, 46.0f).withCentre (c); g.setColour (mix (mix (scr::panelEdge, scr::text, 0.3f), scr::red, sat)); g.fillRoundedRectangle (q, 4.0f); for (int w = 0; w < 5; ++w) { g.setColour (hue (k + 1)); g.fillRoundedRectangle (q.getX() - 4.0f, q.getY() + 6.0f + 7.4f * (float) w, q.getWidth() + 8.0f, 4.6f, 2.2f); } }
    }
};
} // namespace xazaui
