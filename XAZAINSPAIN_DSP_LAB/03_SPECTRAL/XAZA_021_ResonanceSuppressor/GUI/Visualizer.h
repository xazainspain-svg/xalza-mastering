// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Radar table: angle = frequency (one turn from 25 Hz to 20 kHz), relief = output level, towers = reduction where the suppressor acts.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 260, "SWEEP OVER THE SPECTRUM: TOWERS OF LIGHT ARE RESONANCES BEING CALMED" };

struct Scene
{
    World w;
    float turn = 0.0f; std::array<float, 96> hold {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float step = f.dt * 2.6f; const auto& curve = p.engine.reductionDb; const int n = (int) curve.size(); auto index = [n] (int i) { return juce::jlimit (0, n, juce::roundToInt ((float) n * std::log (Frame::hz ((float) i / 96.0f * 47.0f) / 20.0f) / std::log (1000.0f))); };
        for (int i = 0; i < 96; ++i) { float d = 0.0f; for (int k = index (i); k < juce::jmax (index (i) + 1, index (i + 1)) && k < n; ++k) d = juce::jmax (d, -curve[(size_t) k].load()); const float an = tau * (float) i / 96.0f, ago = std::fmod (turn - an + tau, tau); if (ago < step + 0.07f) hold[(size_t) i] = juce::jmax (hold[(size_t) i], ramp (d, 0.2f, 9.0f)); hold[(size_t) i] *= std::exp (-f.dt / 1.5f); }
        turn = std::fmod (turn + step, tau); w.begin (a, f, { .pitch = 0.78f, .yaw = 0.0f, .sway = 0.30f, .size = 0.90f }); w.base (-0.75f, 0.35f); const float R = 0.88f; auto at = [] (float r, float an, float y) { return V { r * std::sin (an), y, -r * std::cos (an) }; };
        w.set (mix (scr::panelEdge, scr::text, 0.25f), 0.8f); w.lathe ({ 0, -0.75f, 0 }, { { 0.62f, 0.0f }, { 0.40f, 0.12f }, { 0.36f, 0.45f }, { R + 0.06f, 0.62f }, { R + 0.06f, 0.75f }, { R, 0.77f } }, 40);
        w.set (scr::green, 0.4f); w.mesh (96, 9, [&] (int i, int j) { const float r = R * (float) j / 8.0f, v = Frame::at (f.out, (float) i / 96.0f * 47.0f), ph = (float) j / 8.0f; return at (r, tau * (float) i / 96.0f, 0.02f + 0.34f * v * std::exp (-12.0f * (ph - 0.62f) * (ph - 0.62f)) * (j == 0 || j == 8 ? 0.0f : 1.0f)); }, [&] (int i, int j) { const float ago = std::fmod (turn - tau * (float) i / 96.0f + tau, tau); return mix (mix (scr::background, scr::green, 0.16f + (j == 8 ? 0.3f : 0.0f)), scr::green, 0.85f * unit (1.0f - ago / 1.5f)); }, true, false);
        w.hair (at (0, 0, 0.36f), at (R, turn, 0.36f), 3.0f, scr::green); w.set (scr::green.withAlpha (0.22f), 0.0f, 1.0f); w.quad (at (0.02f, turn, 0.0f), at (R, turn, 0.0f), at (R, turn, 0.36f), at (0.02f, turn, 0.36f)); w.set (scr::text, 0.9f); w.rod ({ 0, 0, 0 }, { 0, 0.42f, 0 }, 0.035f);
        for (int i = 0; i < 96; ++i) if (hold[(size_t) i] > 0.03f) { const float h = hold[(size_t) i], an = tau * (float) i / 96.0f; w.set (serA, 0.6f, 0.6f); w.rod (at (R * 0.62f, an, 0.0f), at (R * 0.62f, an, 0.25f + 0.95f * h), 0.026f, 0.012f); w.ball (at (R * 0.62f, an, 0.25f + 0.95f * h), 0.03f + 0.03f * h); w.flare (at (R * 0.62f, an, 0.25f + 0.95f * h), 0.12f + 0.28f * h, serA.withAlpha (0.6f * h)); }
        w.end (g); const char* names[] = { "25", "130", "700", "3.8k" }; for (int k = 0; k < 4; ++k) w.label (g, at (R + 0.13f, tau * (float) k / 4.0f, 0.02f), names[k], 10.0f, scr::text);
    }
};
} // namespace xazaui
