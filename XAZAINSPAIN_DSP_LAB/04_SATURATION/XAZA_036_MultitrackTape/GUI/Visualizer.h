// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Tracks from low to high frequency; the recorded magnetisation of the last seconds scrolls to the left.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "24 TRACKS OF TAPE RUNNING UNDER THE HEAD" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const float top = a.getY() + 17.0f, h = (a.getHeight() - 20.0f) / 24.0f, x1 = a.getRight() - 74.0f, w = (x1 - a.getX() - 24.0f) / (float) Frame::fallN;
        for (int t = 0; t < 24; ++t)
        {
            const float y = top + h * (float) t; g.setColour (mix (scr::panel, scr::text, t % 2 ? 0.05f : 0.09f)); g.fillRect (a.getX() + 24.0f, y, x1 - a.getX() - 24.0f, h - 1.0f); const auto col = hue (t / 6);
            for (int k = 0; k < Frame::fallN; ++k) { const float v = f.fall[(size_t) k][(size_t) (2 * (23 - t) + 1)]; if (v < 0.05f) continue; g.setColour (col.withAlpha (unit (v * 1.15f))); const float hh = (h - 1.0f) * unit (0.3f + v); g.fillRect (x1 - w * (float) (k + 1), y + (h - 1.0f - hh) * 0.5f, w * 0.86f, hh); }
            const float v = f.out[(size_t) (2 * (23 - t) + 1)]; g.setColour (scr::panelEdge); g.fillRect (x1 + 16.0f, y, 52.0f, h - 1.5f); g.setColour (v > 0.85f ? scr::red : col); g.fillRect (x1 + 16.0f, y, 52.0f * v, h - 1.5f); if (t % 3 == 0) words (g, juce::String (t + 1), Rect (a.getX(), y - 3.0f, 20.0f, 12.0f), 9.5f, scr::dim, juce::Justification::centredRight);
        }
        g.setColour (scr::text.withAlpha (0.85f)); g.fillRoundedRectangle (x1 + 2.0f, top - 3.0f, 8.0f, h * 24.0f + 5.0f, 3.0f); g.setColour (scr::red); g.fillRect (x1 + 5.0f, top, 2.0f, h * 24.0f);
    }
};
} // namespace xazaui
