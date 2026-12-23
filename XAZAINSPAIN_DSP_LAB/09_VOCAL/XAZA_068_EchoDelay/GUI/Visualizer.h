// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The rails are seconds: left channel behind, right in front. Each echo glows when it is actually heard and shrinks with the feedback.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Top, 120, "REPEATED SUNS: ONE FOR EVERY ECHO, AT ITS REAL DISTANCE IN TIME" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const float tl = s.timeMsL * 0.001f, tr = (int) s.mode == 0 ? tl : juce::jmax (0.001f, s.timeMsR * 0.001f), span = juce::jlimit (0.25f, 16.0f, juce::jmax (tl, tr) * 6.5f); w.begin (a, f, { .pitch = 0.44f, .yaw = 0.0f, .sway = 0.06f, .lift = -0.04f, .size = 0.92f }); const float fl = -0.62f, x0 = -w.ax * 0.88f, W = w.ax * 1.72f; w.base (fl, 0.45f); const float step = span > 6.0f ? 1.0f : span > 1.5f ? 0.25f : 0.05f; for (float t = 0.0f; t <= span + 0.001f; t += step) w.hair ({ x0 + W * t / span, fl + 0.01f, -0.95f }, { x0 + W * t / span, fl + 0.01f, 0.95f }, 1.2f, scr::dim.withAlpha (0.8f));
        for (int side = 0; side < 2; ++side) { const float t0 = side == 0 ? tl : tr, z = side == 0 ? -0.62f : 0.62f; w.set (mix (scr::panelEdge, scr::text, 0.35f), 0.9f); w.rod ({ x0 - 0.3f, fl + 0.03f, z }, { x0 + W + 0.2f, fl + 0.03f, z }, 0.022f); for (int k = 0; k < 10; ++k) { const float t = t0 * (float) k; if (t > span * 1.02f) break; const float keep = k == 0 ? 1.0f : std::pow (juce::jlimit (0.05f, 1.0f, s.feedback), 0.55f * (float) (k - 1)), v = ramp (f.ago (t).in, -44.0f, -3.0f) * keep, R = 0.07f + 0.44f * keep * (0.35f + 0.65f * v); const auto col = k == 0 ? scr::text : mix (serA, scr::red, (float) k / 9.0f); const V c { x0 + W * t / span, fl + 0.05f + R, z }; w.set (mix (mix (scr::background, col, 0.35f), col, v), 0.6f, 0.15f + 0.65f * v); w.ball (c, R); w.flare (c, R * 2.2f, col.withAlpha (0.50f * v)); } }
        w.end (g); w.label (g, { x0 - 0.75f, fl + 0.1f, -0.62f }, "L", 12.0f, scr::text); w.label (g, { x0 - 0.75f, fl + 0.1f, 0.62f }, "R", 12.0f, scr::text);
    }
};
} // namespace xazaui
