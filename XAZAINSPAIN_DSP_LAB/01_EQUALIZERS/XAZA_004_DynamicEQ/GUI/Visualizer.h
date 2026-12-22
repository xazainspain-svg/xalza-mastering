// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// One beating core per band; it leaves the centre line when the dynamics lift it or push it down.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "SIX BANDS: SIZE = LEVEL, HEIGHT = GAIN MOVEMENT" };

struct Scene
{
    float y[6] {}, s[6] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float mid = a.getCentreY() + 5.0f, w = a.getWidth() / 6.0f; line (g, { a.getX() + 10, mid }, { a.getRight() - 10, mid }, 1.0f, scr::panelEdge);
        for (int i = 0; i < 6; ++i)
        {
            const auto id = [&] (const char* n) { return "b" + juce::String (i + 1) + n; }; const bool on = value (p, id ("On")) > 0.5f, dyn = value (p, id ("Dyn")) > 0.5f; const float hz = value (p, id ("Freq"));
            const float off = on && dyn ? p.meters().offsetDb[(size_t) i].load() : 0.0f, lev = Frame::at (f.out, Frame::bandAt (hz));
            y[i] = ease (y[i], off, f.dt, 0.05f); s[i] = ease (s[i], lev, f.dt, 0.06f);
            const Pt c (a.getX() + w * ((float) i + 0.5f), mid - juce::jlimit (-1.0f, 1.0f, y[i] / 12.0f) * a.getHeight() * 0.32f); const float r = 7.0f + 30.0f * s[i]; const auto col = on ? hue (i) : scr::dim;
            line (g, { c.x, mid }, c, 2.0f, col.withAlpha (0.6f)); if (on) glow (g, c, r * 2.0f, col.withAlpha (0.35f));
            for (int k = 1; k < 4; ++k) ring (g, c, r + (float) k * (4.0f + 9.0f * s[i]), 1.0f, col.withAlpha ((on ? 0.4f : 0.15f) / (float) k)); dot (g, c, r, col.withAlpha (on ? 0.95f : 0.3f));
            words (g, on && dyn ? signedDb (y[i]) : (hz < 1000.0f ? juce::String ((int) hz) : juce::String (hz / 1000.0f, 1) + "k"), Rect (70, 12).withCentre ({ c.x, a.getBottom() - 8.0f }), 10.0f, on ? scr::text : scr::dim);
        }
    }
};
} // namespace xazaui
