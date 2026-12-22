// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Four courses from low to high. Bricks light up with the level of their region and are pushed out of line by the band limiter.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "THE WALL: EACH COURSE IS A BAND; LOOSE BRICKS ARE REDUCTION" };

struct Scene
{
    float gr[4] {}, fin = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        fin = ease (fin, -p.meters().finalGrDb.load(), f.dt, 0.05f); const float lim[] = { 25, 160, 1000, 6000, 20000 }; const int n = juce::jmin (4, (int) p.meters().bandGrDb.size()), cols = 16; const float top = a.getY() + 20.0f, h = (a.getHeight() - 24.0f) / 4.0f, w = (a.getWidth() - 60.0f) / (float) cols;
        for (int k = 0; k < n; ++k)
        {
            gr[k] = ease (gr[k], -p.meters().bandGrDb[(size_t) k].load(), f.dt, 0.05f); const float y = top + h * (float) (n - 1 - k), out = 24.0f * ramp (gr[k], 0.0f, 8.0f);
            for (int c = -1; c < cols; ++c) { const float b = ((float) c + 1.0f) / (float) cols, v = Frame::mean (f.out, lim[k] * std::pow (lim[k + 1] / lim[k], b * 0.9f), lim[k] * std::pow (lim[k + 1] / lim[k], b * 0.9f + 0.1f)), kick = out * std::sin ((float) (c * 13 + k * 7)); Path q; const float x = a.getX() + w * ((float) c + (k % 2 ? 0.5f : 0.0f)) + w * 0.5f; q.addRoundedRectangle (-w * 0.5f + 1.5f, -h * 0.5f + 1.5f, w - 3.0f, h - 3.0f, 2.0f); q.applyTransform (juce::AffineTransform::rotation (kick * 0.012f).translated (x + 0.2f * kick, y + h * 0.5f + 0.35f * kick)); fill (g, q, mix (mix (scr::background, scr::green, 0.22f), hue (k), unit (v * 1.2f))); }
            words (g, juce::String (-gr[k], 1), Rect (a.getRight() - 50.0f, y, 46.0f, h), 12.0f, gr[k] > 0.3f ? scr::red : scr::dim, juce::Justification::centredRight);
        }
        g.setColour (scr::red.withAlpha (0.25f + 0.75f * ramp (fin, 0.0f, 6.0f))); g.fillRect (a.getX(), top - 5.0f, a.getWidth() - 56.0f, 2.5f);
    }
};
} // namespace xazaui
