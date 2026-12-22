// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Spirograph: the output wave bends the petals; the more the peaks are rounded off, the closer the drawing gets to a circle.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "DRAWN WITH CURVE TEMPLATES: ONE FLOWER EVERY HALF SECOND" };

struct Scene
{
    std::vector<Path> done; float age = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const float R = a.getHeight() * 0.36f, step = R * 2.5f; const int n = juce::jmax (2, (int) (a.getWidth() / step)); age += f.dt; float top = 0.02f; for (float v : f.outL) top = juce::jmax (top, std::abs (v)); const float lev = 0.30f + 0.70f * f.level(), sharp = ramp (f.outCrest, 2.0f, 16.0f);
        auto flower = trace (721, [&] (int i) { const float t = tau * 5.0f * (float) i / 720.0f, w = f.outL[(size_t) ((i * 5) % 500)] / top, r = lev * (0.66f + 0.20f * std::cos (t * 1.4f) + 0.16f * sharp * w); return Pt (R * r * std::sin (t) + R * 0.16f * lev * std::sin (t * 2.4f), -R * r * std::cos (t) + R * 0.16f * lev * std::cos (t * 2.4f)); });
        if (age > 0.5f && f.live) { age = 0.0f; done.push_back (flower); if ((int) done.size() > n - 1) done.erase (done.begin()); }
        for (int k = 0; k <= (int) done.size(); ++k) { const int back = (int) done.size() - k; const Pt c (a.getRight() - step * (0.5f + (float) back) - (back > 0 ? step * 0.0f : 0.0f), a.getCentreY() + 6.0f); auto q = k == (int) done.size() ? flower : done[(size_t) k]; q.applyTransform (juce::AffineTransform::translation (c.x, c.y)); if (back == 0) { ring (g, c, R, 1.0f, scr::panelEdge); ring (g, c, R + 5.0f, 1.0f, scr::panelEdge); for (int m = 0; m < 24; ++m) line (g, polar (c, R, tau * (float) m / 24.0f), polar (c, R + 5.0f, tau * (float) m / 24.0f), 1.0f, scr::panelEdge); } ink (g, q, back == 0 ? 1.7f : 1.1f, hue (k + 1).withAlpha (back == 0 ? 1.0f : juce::jmax (0.18f, 0.85f - 0.1f * (float) back))); }
    }
};
} // namespace xazaui
