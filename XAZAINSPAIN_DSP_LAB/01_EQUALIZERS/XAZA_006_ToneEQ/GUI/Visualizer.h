// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The dial of an old receiver: lamps behind the glass follow the output spectrum, two needles the brightness before and after.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 132, "TUNING GLASS: NEEDLES AT THE CENTRE OF THE TONE, *BEFORE* AND *AFTER*" };

struct Scene
{
    World w;
    static std::vector<Colour> keys() { return { scr::text, scr::red }; }
    float x0 = 24.0f, x1 = 24.0f;
    static float centre (const Frame::Bands& b) { float s = 0, n = 1.0e-3f; for (int i = 0; i < Frame::bands; ++i) { const float v = b[(size_t) i] * b[(size_t) i]; s += v * (float) i; n += v; } return s / n; }
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        if (f.live) { x0 = ease (x0, centre (f.in), f.dt, 0.3f); x1 = ease (x1, centre (f.out), f.dt, 0.3f); }
        w.begin (a, f, { .pitch = 0.24f, .yaw = 0.0f, .sway = 0.05f }); w.ground (-0.86f, mix (scr::panel, scr::text, 0.10f), 0.4f); auto X = [&] (float b) { return w.ax * 0.93f * (b / 23.5f - 1.0f); };
        for (int i = 0; i < Frame::bands; ++i) { const float v = f.out[(size_t) i], h = 0.08f + 1.25f * v; w.set (mix (mix (scr::panel, scr::green, 0.35f), scr::green, v), 0.7f, 0.25f + 0.6f * v); w.rod ({ X ((float) i), -0.86f, -0.45f }, { X ((float) i), -0.86f + h, -0.45f }, 0.11f, 0.09f); w.flare ({ X ((float) i), -0.86f + h * 0.7f, -0.45f }, 0.5f * v, scr::green.withAlpha (0.35f * v)); }
        w.set (scr::text.withAlpha (0.10f), 0.9f); w.box ({ 0, -0.08f, 0.15f }, { w.ax * 0.96f, 0.74f, 0.03f }); w.set (mix (scr::panelEdge, scr::text, 0.4f), 0.9f); w.box ({ 0, -0.84f, 0.15f }, { w.ax * 0.97f, 0.05f, 0.10f }, 0.03f); w.box ({ 0, 0.66f, 0.15f }, { w.ax * 0.97f, 0.035f, 0.07f }, 0.02f);
        const float marks[] = { 30, 40, 60, 80, 100, 150, 200, 300, 400, 600, 800, 1000, 1500, 2000, 3000, 4000, 6000, 8000, 10000, 15000, 20000 }; auto big = [] (float m) { return m == 100 || m == 1000 || m == 10000 || m == 40 || m == 400 || m == 4000; };
        for (float m : marks) w.hair ({ X (Frame::bandAt (m)), 0.62f, 0.20f }, { X (Frame::bandAt (m)), big (m) ? 0.34f : 0.46f, 0.20f }, big (m) ? 2.0f : 1.0f, scr::text);
        for (int k = 0; k < 2; ++k) { const float x = X (k == 0 ? x0 : x1), z = 0.26f + 0.07f * (float) k; const auto col = k == 0 ? scr::text : scr::red; w.set (col, 0.9f, 0.3f); w.rod ({ x, -0.78f, z }, { x, 0.60f, z }, 0.035f, 0.014f); w.ball ({ x, -0.72f, z }, 0.085f); }
        w.end (g); for (float m : marks) if (big (m)) w.label (g, { X (Frame::bandAt (m)), 0.20f, 0.2f }, m < 1000 ? juce::String ((int) m) : juce::String ((int) (m / 1000)) + "k", 11.5f, scr::text);
    }
};
} // namespace xazaui
