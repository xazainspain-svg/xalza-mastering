// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Standing waves with 1 .. 5 bellies. String 1 swings with the input, the others with the generated level of each harmonic.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "FIVE STRINGS: THE FUNDAMENTAL AND THE HARMONICS IT CREATES" };

struct Scene
{
    double t = 0.0; float amp[5] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        t += f.dt; const float gen = ramp (p.meters().genPeakDb.load(), -70.0f, -14.0f), top = a.getY() + 22.0f, dy = (a.getHeight() - 28.0f) / 5.0f; const float lvl[] = { f.inLevel(), ramp (value (p, "h2"), -80.0f, -6.0f) * gen, ramp (value (p, "h3"), -80.0f, -6.0f) * gen, ramp (value (p, "h4"), -80.0f, -6.0f) * gen, ramp (value (p, "h5"), -80.0f, -6.0f) * gen };
        for (int k = 0; k < 5; ++k)
        {
            amp[k] = ease (amp[k], lvl[k], f.dt, 0.07f); const float y = top + dy * ((float) k + 0.5f), h = dy * 0.62f * amp[k], x0 = a.getX() + 40.0f, w = a.getWidth() - 60.0f; const auto col = hue (k);
            for (int m = 0; m < 5; ++m) { const float s = std::cos ((float) (t * 9.0) + 0.5f * (float) m) ; ink (g, trace (121, [&] (int i) { const float u = (float) i / 120.0f; return Pt (x0 + w * u, y + h * s * std::sin (u * 3.14159f * (float) (k + 1))); }), m == 0 ? 2.2f : 1.0f, col.withAlpha (m == 0 ? 1.0f : 0.28f)); }
            for (int q = 0; q <= k + 1; ++q) dot (g, { x0 + w * (float) q / (float) (k + 1), y }, q == 0 || q == k + 1 ? 4.5f : 2.6f, mix (col, scr::text, 0.4f)); words (g, "H" + juce::String (k + 1), Rect (30, 14).withCentre ({ a.getX() + 18.0f, y }), 12.0f, col);
        }
    }
};
} // namespace xazaui
