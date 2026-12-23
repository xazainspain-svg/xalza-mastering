// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Three solids compose the poster. Each leaves copies to the right that last as long as the decay of its band.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 120, "BALL = LOW, CUBE = MID, PYRAMID = HIGH; THEIR COPIES ARE THE TAIL" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const float lim[] = { 25.0f, s.lowFreq, s.highFreq, 20000.0f }, d[] = { s.decay * s.lowMul, s.decay * s.midMul, s.decay * s.highMul }; const Colour col[] = { scr::red, serA, serB }; w.begin (a, f, { .pitch = 0.30f, .yaw = 0.0f, .sway = 0.07f, .size = 0.92f }); const float fl = -0.78f, W = 2.0f * w.ax / 3.0f; w.base (fl, 0.25f);
        for (int k = 0; k < 3; ++k)
        {
            const float x0 = -w.ax * 0.98f + W * (float) k + 0.78f, room = W - 1.9f; for (int c = 0; c < 9; ++c) { const float t = 0.12f * (float) c, v = Frame::mean (f.fall[(size_t) juce::jmin (Frame::fallN - 1, c * 2)], lim[k], lim[k + 1]) * std::exp (-6.9f * t / juce::jmax (0.2f, d[k]) * 0.35f), r = 0.66f * (0.30f + 0.70f * v), al = c == 0 ? 1.0f : juce::jlimit (0.05f, 0.45f, v * 0.7f - 0.03f * (float) c); w.set (col[k].withAlpha (al), 0.7f, c == 0 ? 0.10f : 0.65f); w.push(); w.move ({ x0 + room * (float) c / 8.0f * (0.35f + 0.65f * s.space), fl + r, -0.12f * (float) c }); if (k == 0) { if (c == 0) w.ball ({}, r); else w.blob ({}, { r, r, r }, 26, 15); } else if (k == 1) { w.rotY (0.5f + 0.3f * (float) f.time * 0.6f - 0.06f * (float) c); w.box ({}, { r * 0.76f, r, r * 0.76f }, c == 0 ? 0.04f : 0.0f); } else { w.rotY (0.4f + 0.3f * (float) f.time * 0.6f - 0.06f * (float) c); w.lathe ({ 0, -r, 0 }, { { 0.0f, 0.0f }, { r * 1.15f, 0.0f }, { 0.0f, r * 2.0f } }, 4); } w.pop(); }
            const float b0 = -w.ax * 0.98f + W * (float) k + 0.10f, len = (W - 0.9f) * unit (d[k] / 10.0f); w.set (mix (scr::panelEdge, scr::panel, 0.3f), 0.3f); w.box ({ b0 + (W - 0.9f) * 0.5f, fl + 0.02f, 0.85f }, { (W - 0.9f) * 0.5f, 0.02f, 0.06f }); w.set (col[k], 0.5f, 0.2f); w.box ({ b0 + len * 0.5f, fl + 0.05f, 0.85f }, { len * 0.5f, 0.05f, 0.07f }); 
        }
        w.end (g); for (int k = 0; k < 3; ++k) w.label (g, { -w.ax * 0.98f + W * (float) (k + 1) - 0.55f, fl + 0.06f, 0.85f }, juce::String (d[k], 1) + " s", 12.0f, scr::text);
    }
};
} // namespace xazaui
