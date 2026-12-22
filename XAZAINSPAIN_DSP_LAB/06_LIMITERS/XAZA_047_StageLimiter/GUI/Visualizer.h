// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Theatre: the singer is the output wave, the lights close as each stage reduces, the curtain opens with the level.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Top, 160, "TWO SPOTLIGHTS: *STAGE 1* AND *STAGE 2* DIM WHAT THEY HOLD BACK" };

struct Scene
{
    static std::vector<Colour> keys() { return { serA, serB }; }
    float g1 = 0.0f, g2 = 0.0f, open = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        g1 = ease (g1, ramp (-p.meters().gr1Db.load(), 0.0f, 8.0f), f.dt, 0.08f); g2 = ease (g2, ramp (-p.meters().gr2Db.load(), 0.0f, 8.0f), f.dt, 0.04f); open = ease (open, f.live ? 0.35f + 0.65f * f.level() : 0.0f, f.dt, 0.5f); const float floor = a.getBottom() - 20.0f; const Pt c (a.getCentreX(), floor);
        g.setColour (mix (scr::panel, scr::green, 0.14f)); g.fillRect (a.getX() - 6.0f, floor, a.getWidth() + 12.0f, 30.0f); for (int k = 0; k < 2; ++k) { const Pt s (a.getCentreX() + (k == 0 ? -1.0f : 1.0f) * a.getWidth() * 0.22f, a.getY() + 8.0f); const float gr = k == 0 ? g1 : g2, w = 150.0f - 105.0f * gr, al = 0.42f - 0.26f * gr; const auto col = k == 0 ? serA : serB; Path beam; beam.addQuadrilateral (s.x - 5, s.y, s.x + 5, s.y, c.x + w, floor + 4, c.x - w, floor + 4); g.setGradientFill (juce::ColourGradient (col.withAlpha (al), s.x, s.y, col.withAlpha (al * 0.25f), c.x, floor, false)); g.fillPath (beam); g.setColour (col.withAlpha (al)); g.fillEllipse (Rect (2 * w, 17.0f).withCentre ({ c.x, floor + 5.0f })); }
        const int n = 64; const float ww = juce::jmin (330.0f, a.getWidth() * 0.32f); for (int i = 0; i < n; ++i) { const float u = (float) i / (float) (n - 1) * 2.0f - 1.0f, v = std::abs (f.outL[(size_t) (i * 7)]) + std::abs (f.outR[(size_t) (i * 7)]), h = (6.0f + 130.0f * std::sqrt (v * 0.5f)) * (1.0f - 0.65f * u * u); g.setColour (mix (scr::green, scr::text, 0.35f)); g.fillRoundedRectangle (c.x + u * ww * 0.5f - 1.6f, floor - juce::jmin (h, a.getHeight() - 50.0f), 3.2f, juce::jmin (h, a.getHeight() - 50.0f), 1.6f); }
        for (float s : { -1.0f, 1.0f }) { const float w = a.getWidth() * (0.44f - 0.24f * open); for (int k = 0; k < 11; ++k) { const float u = (float) k / 11.0f, x = s < 0 ? a.getX() - 6.0f + w * u : a.getRight() + 6.0f - w * (u + 1.0f / 11.0f), fw = w / 11.0f; juce::ColourGradient cg (mix (scr::red, scr::background, 0.75f), x, 0, mix (scr::red, scr::background, 0.75f), x + fw, 0, false); cg.addColour (0.5, mix (scr::red, scr::background, 0.25f)); g.setGradientFill (cg); g.fillRect (x, a.getY() - 6.0f, fw + 0.5f, a.getHeight() - 8.0f + 3.0f * std::sin ((float) k * 1.6f + (float) f.time)); } }
        words (g, juce::String (p.meters().gr1Db.load(), 1), Rect (50, 16).withCentre ({ a.getCentreX() - ww * 0.5f - 60.0f, floor + 9.0f }), 13.0f, serA); words (g, juce::String (p.meters().gr2Db.load(), 1), Rect (50, 16).withCentre ({ a.getCentreX() + ww * 0.5f + 60.0f, floor + 9.0f }), 13.0f, serB);
    }
};
} // namespace xazaui
