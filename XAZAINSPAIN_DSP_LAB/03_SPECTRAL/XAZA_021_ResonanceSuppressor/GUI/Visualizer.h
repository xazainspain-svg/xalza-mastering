// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Sonar: angle = frequency (one turn from 25 Hz to 20 kHz), brightness = output level, blips = reduction where the suppressor acts.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 260, "SWEEP OVER THE SPECTRUM: ECHOES ARE RESONANCES BEING CALMED" };

struct Scene
{
    float turn = 0.0f; std::array<float, 96> hold {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float step = f.dt * 2.6f; const Pt c = a.getCentre(); const float R = a.getWidth() * 0.46f; const auto& curve = p.engine.reductionDb; const int n = (int) curve.size(); auto index = [n] (int i) { return juce::jlimit (0, n, juce::roundToInt ((float) n * std::log (Frame::hz ((float) i / 96.0f * 47.0f) / 20.0f) / std::log (1000.0f))); };
        for (int i = 0; i < 96; ++i) { float d = 0.0f; for (int k = index (i); k < juce::jmax (index (i) + 1, index (i + 1)) && k < n; ++k) d = juce::jmax (d, -curve[(size_t) k].load()); const float an = tau * (float) i / 96.0f, ago = std::fmod (turn - an + tau, tau); if (ago < step + 0.07f) hold[(size_t) i] = juce::jmax (hold[(size_t) i], ramp (d, 0.2f, 9.0f)); hold[(size_t) i] *= std::exp (-f.dt / 1.5f); }
        turn = std::fmod (turn + step, tau); dot (g, c, R, mix (scr::background, scr::green, 0.06f)); for (int k = 1; k <= 4; ++k) ring (g, c, R * (float) k / 4.0f, 1.0f, scr::green.withAlpha (k == 4 ? 0.7f : 0.22f)); for (int k = 0; k < 8; ++k) line (g, c, polar (c, R, tau * (float) k / 8.0f), 0.7f, scr::green.withAlpha (0.18f));
        for (int k = 0; k < 28; ++k) { Path s; s.addPieSegment (disc (c, R), turn - 0.05f * (float) (k + 1), turn - 0.05f * (float) k + 0.01f, 0.0f); fill (g, s, scr::green.withAlpha (0.24f * (1.0f - (float) k / 28.0f))); } line (g, c, polar (c, R, turn), 2.0f, scr::green);
        ink (g, trace (97, [&] (int i) { const float u = (float) (i % 96) / 96.0f; return polar (c, R * (0.12f + 0.80f * Frame::at (f.out, u * 47.0f)), tau * (float) i / 96.0f); }), 1.0f, scr::green.withAlpha (0.55f));
        for (int i = 0; i < 96; ++i) if (hold[(size_t) i] > 0.03f) { const float h = hold[(size_t) i]; const auto q = polar (c, R * (0.12f + 0.80f * Frame::at (f.out, (float) i / 96.0f * 47.0f)), tau * (float) i / 96.0f); glow (g, q, 7.0f + 14.0f * h, serA.withAlpha (0.8f * h)); dot (g, q, 2.0f + 3.0f * h, serA); }
        const char* names[] = { "25", "130", "700", "3.8k" }; for (int k = 0; k < 4; ++k) words (g, names[k], Rect (34, 12).withCentre (polar (c, R + 11.0f, tau * (float) k / 4.0f)), 9.5f, scr::dim);
    }
};
} // namespace xazaui
