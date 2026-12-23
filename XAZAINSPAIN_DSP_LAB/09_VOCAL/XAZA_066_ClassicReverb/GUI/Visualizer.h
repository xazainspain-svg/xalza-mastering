// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Nave seen from the altar. The next arches are lit by the past level of the voice and darken at the speed of the decay.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 130, "HALL: EACH ARCH IS A MOMENT LATER, LIT BY WHAT WAS SAID THEN" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const int n = 14; w.begin (a, f, { .pitch = 0.07f, .yaw = 0.0f, .sway = 0.14f, .dist = 3.4f }); w.fog = 0.05f; const float fl = -0.80f, W = juce::jmin (w.ax * 0.86f, 4.6f), step = 1.15f * (0.6f + 0.5f * s.size); w.ground (fl, mix (scr::panel, scr::green, 0.18f), 0.5f);
        for (int k = n; k >= 0; --k) { const float t = s.predelayMs * 0.001f + 0.10f * (float) k * s.size, v = ramp (f.ago (t).out - 60.0f * t / juce::jmax (0.2f, s.decaySec), -60.0f, -3.0f), z = 0.4f - step * (float) k; const auto lit = mix (mix (scr::background, scr::text, 0.16f), mix (serA, scr::green, (float) k / (float) n), 0.10f + 0.80f * v);
            w.set (lit, 0.25f, 0.65f * v); const int m = 30; w.mesh (m, 5, [&] (int i, int j) { const float th = 0.17f, in = (j == 1 || j == 2) ? th : 0.0f, zz = (j == 2 || j == 3) ? -0.26f : 0.0f; V q; if (i < 3) q = { -W + in, fl + (0.35f - fl) * (float) i / 3.0f, 0 }; else if (i > m - 4) q = { W - in, fl + (0.35f - fl) * (float) (m - 1 - i) / 3.0f, 0 }; else { const float an = 3.14159f * (float) (i - 3) / (float) (m - 7), pt = std::sin (an); q = { -(W - in) * std::cos (an), 0.35f + (1.05f - in) * pt, 0 }; } q.z = z + zz; return q; }, nullptr);
            for (float x : { -1.0f, 1.0f }) { w.set (mix (lit, scr::text, 0.12f), 0.35f, 0.5f * v); w.lathe ({ x * W * 0.62f, fl, z - 0.13f }, { { 0.17f, 0.0f }, { 0.17f, 0.10f }, { 0.10f, 0.16f }, { 0.09f, 1.10f }, { 0.17f, 1.24f }, { 0.17f, 1.32f }, { 0.0f, 1.32f } }, 12); w.flare ({ x * W * 0.62f, fl + 1.55f, z - 0.13f }, 0.34f, serA.withAlpha (0.75f * v)); w.set (mix (serA, scr::text, 0.4f), 0.4f, 0.2f + 0.8f * v); w.ball ({ x * W * 0.62f, fl + 1.46f, z - 0.13f }, 0.10f); } }
        w.flare ({ 0, 0.2f, 0.4f - step * (float) n }, 2.2f, serA.withAlpha (0.6f * ramp (p.wetLevelDb(), -48.0f, 0.0f))); w.end (g); g.setColour (scr::background.withAlpha (0.75f)); g.fillRoundedRectangle (a.getRight() - 118.0f, a.getBottom() - 18.0f, 114.0f, 16.0f, 4.0f); words (g, "GONE IN " + juce::String (s.decaySec, 1) + " s", Rect (a.getRight() - 118.0f, a.getBottom() - 17.0f, 108.0f, 14.0f), 12.0f, scr::text, juce::Justification::centredRight);
    }
};
} // namespace xazaui
