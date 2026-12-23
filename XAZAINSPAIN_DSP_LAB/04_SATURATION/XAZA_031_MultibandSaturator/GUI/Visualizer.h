// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Embers: flame height = level entering the saturator of the band, whiteness = what the plug-in adds there.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "ONE FIRE PER BAND: THE DRIVE FEEDS THE FLAMES" };

struct Scene
{
    World w;
    float h[4] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const int n = juce::jlimit (2, 4, (int) p.readParams().numBands); const float hot = ramp (f.addDb, -60.0f, -18.0f), t = (float) f.time; w.begin (a, f, { .pitch = 0.28f, .yaw = 0.0f, .sway = 0.10f }); w.base (-0.95f, 0.45f);
        for (int k = 0; k < n; ++k)
        {
            h[k] = ease (h[k], ramp (p.meters().drivePeakDb[(size_t) k].load(), -46.0f, 8.0f), f.dt, 0.06f); const float x = w.ax * 0.97f * (2.0f * ((float) k + 0.5f) / (float) n - 1.0f), H = 1.55f * h[k]; w.flare ({ x, -0.6f, 0.2f }, 0.9f + 1.0f * h[k], scr::red.withAlpha (0.55f * h[k]));
            for (int i = 0; i < 7; ++i) { const float an = 0.9f * (float) i; w.push(); w.move ({ x, -0.84f, 0 }); w.rotY (an); w.set (mix (mix (scr::background, juce::Colours::brown, 0.35f), scr::red, unit (h[k] * 0.9f * (0.6f + 0.4f * std::sin (t * 3.0f + (float) i)))), 0.2f, 0.5f * h[k]); w.rod ({ -0.62f, -0.03f, 0 }, { 0.62f, 0.09f, 0 }, 0.075f); w.pop(); }
            for (int i = 0; i < 9; ++i) { const float an = tau * (float) i / 9.0f; w.set (mix (scr::panelEdge, scr::text, 0.22f), 0.3f); w.ball ({ x + 0.82f * std::sin (an), -0.88f, 0.82f * std::cos (an) }, 0.13f); }
            for (int i = 0; i < 9; ++i)
            {
                const float an = tau * (float) i / 8.0f, r0 = i == 8 ? 0.0f : 0.30f, tall = H * (i == 8 ? 1.0f : 0.50f + 0.28f * std::sin (t * (6.0f + (float) i * 0.7f) + (float) (i * 5 + k * 3))); if (tall < 0.05f) continue; std::vector<V> q; for (int j = 0; j < 12; ++j) { const float u = (float) j / 11.0f, sw = 0.16f * u * std::sin (t * 7.0f - u * 5.0f + (float) (i * 2 + k)); q.push_back ({ x + r0 * std::sin (an) * (1.0f - 0.7f * u) + sw, -0.82f + tall * u, r0 * std::cos (an) * (1.0f - 0.7f * u) + sw * 0.5f }); }
                const float fat = i == 8 ? 0.26f : 0.19f; w.set (scr::red, 0.0f, 1.0f); w.tube (q, [fat] (int j) { const float u = (float) j / 11.0f; return fat * std::pow (1.0f - u, 0.7f) * (0.35f + 1.3f * std::sqrt (u)); }, [&] (int j) { const float u = (float) j / 11.0f; return mix (mix (mix (serA, juce::Colours::white, 0.25f + 0.7f * hot), serA, ramp (u, 0.0f, 0.35f)), scr::red, ramp (u, 0.25f, 0.95f)).withAlpha (0.80f - 0.45f * u); }, 9);
            }
            for (int i = 0; i < 9; ++i) { const float u = std::fmod (t * (0.4f + 0.06f * (float) i) + (float) i * 0.37f, 1.0f), an = (float) i * 2.1f + u * 3.0f; w.set (serA.withAlpha (h[k] * (1.0f - u)), 0.0f, 1.0f); w.ball ({ x + 0.5f * std::sin (an), -0.7f + 1.9f * u, 0.5f * std::cos (an) }, 0.022f); }
        }
        w.end (g);
    }
};
} // namespace xazaui
