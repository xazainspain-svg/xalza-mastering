// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// One planet per band; it leaves its orbit when the dynamics lift it or push it down.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "SIX BANDS: SIZE = LEVEL, HEIGHT = GAIN MOVEMENT" };

struct Scene
{
    World w;
    float y[6] {}, s[6] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        w.begin (a, f, { .pitch = 0.30f, .yaw = 0.0f, .sway = 0.06f }); w.ground (-0.95f, mix (scr::panel, scr::text, 0.10f), 0.35f); juce::String text[6];
        for (int i = 0; i < 6; ++i)
        {
            const auto id = [&] (const char* n) { return "b" + juce::String (i + 1) + n; }; const bool on = value (p, id ("On")) > 0.5f, dyn = value (p, id ("Dyn")) > 0.5f; const float fc = value (p, id ("Freq"));
            y[i] = ease (y[i], on && dyn ? p.meters().offsetDb[(size_t) i].load() : 0.0f, f.dt, 0.05f); s[i] = ease (s[i], Frame::at (f.out, Frame::bandAt (fc)), f.dt, 0.06f);
            const float x = w.ax * (-0.82f + 0.328f * (float) i), up = 0.05f + 0.6f * juce::jlimit (-1.0f, 1.0f, y[i] / 12.0f), r = 0.13f + 0.36f * s[i]; const auto col = on ? hue (i) : mix (scr::dim, scr::panel, 0.4f);
            w.set (mix (scr::panelEdge, scr::text, 0.25f), 0.5f); w.torus ({ x, 0.05f, 0 }, 0.95f, 0.012f, 40, 6); w.set (col, 0.9f, on ? 0.10f : 0.0f); w.ball ({ x, up, 0 }, r); if (on) w.flare ({ x, up, 0 }, r * 2.3f, col.withAlpha (0.30f));
            w.push(); w.move ({ x, up, 0 }); w.rotZ (0.35f); w.rotX (0.25f); for (int k = 1; k < 4; ++k) { w.set (col.withAlpha (on ? 0.75f : 0.3f), 0.5f); w.torus ({}, r + (float) k * (0.055f + 0.06f * s[i]), 0.013f, 36, 5); } w.pop();
            const float an = (float) f.time * (0.5f + s[i]) + (float) i; w.set (scr::text, 0.8f); w.ball ({ x + 0.95f * std::sin (an), 0.05f, 0.95f * std::cos (an) }, 0.045f);
            text[i] = on && dyn ? signedDb (y[i]) : (fc < 1000.0f ? juce::String ((int) fc) : juce::String (fc / 1000.0f, 1) + "k");
        }
        w.end (g); for (int i = 0; i < 6; ++i) w.label (g, { w.ax * (-0.82f + 0.328f * (float) i) + 1.1f, -0.62f, 0.0f }, text[i], 10.5f, scr::text);
    }
};
} // namespace xazaui
