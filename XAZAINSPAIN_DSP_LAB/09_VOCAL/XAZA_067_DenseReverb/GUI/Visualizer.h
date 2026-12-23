// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Valley with pines; mist rises with the wet level. Far, middle and near fog are highs, mids and lows, each clearing at its own speed.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Left, 220, "FOG: THE DENSER THE REVERB, THE FEWER HILLS YOU SEE" };

struct Scene
{
    World w;
    float band[3] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const float d[] = { s.decaySec * s.lowMult, s.decaySec, s.decaySec * s.highMult }, lim[] = { 25.0f, 250.0f, 4000.0f, 20000.0f }; for (int k = 0; k < 3; ++k) { const float v = Frame::mean (f.out, lim[k], lim[k + 1]) * (0.45f + s.mix); band[k] = v > band[k] ? ease (band[k], v, f.dt, 0.15f) : ease (band[k], v, f.dt, juce::jlimit (0.1f, 4.0f, d[k] * 0.5f)); }
        g.setGradientFill (juce::ColourGradient (mix (scr::background, scr::green, 0.30f), 0, a.getY(), mix (scr::background, scr::text, 0.42f), 0, a.getY() + a.getHeight() * 0.45f, false)); g.fillRect (a.expanded (6.0f)); w.begin (a, f, { .pitch = 0.52f, .yaw = 0.0f, .sway = 0.26f, .dist = 5.0f }); const float A = w.ay; auto hill = [&] (float x, float z) { const float far1 = ramp (z, 1.4f, -5.5f); return -0.55f * A - 0.15f + 0.30f * std::sin (x * 1.7f + z * 1.1f) + 0.22f * std::sin (x * 3.1f - z * 1.7f + 1.0f) + 0.55f * far1 * std::sin (x * 1.3f + z * 2.1f + 2.0f) + 0.35f * std::abs (x) + 0.6f * far1; }; const auto low = mix (scr::background, scr::green, 0.42f), high = mix (scr::green, scr::text, 0.25f);
        w.set (mix (scr::text, serA, 0.3f), 0.1f, 0.9f); w.ball ({ 0.75f, 0.62f * A, -4.5f }, 0.30f); w.flare ({ 0.75f, 0.62f * A, -4.5f }, 1.1f, scr::text.withAlpha (0.35f)); w.set (scr::green, 0.1f); w.mesh (34, 46, [&] (int i, int j) { const float z = 2.0f - 7.6f * (float) j / 45.0f, x = (1.5f + 0.40f * (2.0f - z)) * ((float) i / 16.5f - 1.0f); return V { x, hill (x, z), z }; }, [&] (int i, int j) { const float far1 = (float) j / 45.0f; return mix (mix (low, high, 0.5f + 0.5f * std::sin ((float) (i * 5 + j * 3))), mix (scr::background, scr::text, 0.42f), 0.75f * far1 * far1); });
        juce::Random q (67); for (int k = 0; k < 46; ++k) { const float z = 1.5f - 6.0f * (float) (45 - k) / 45.0f, x = (1.2f + 0.36f * (2.0f - z)) * (2.0f * q.nextFloat() - 1.0f), t = 0.09f + 0.06f * q.nextFloat(), y = hill (x, z); w.set (mix (mix (scr::background, scr::green, 0.30f), mix (scr::background, scr::text, 0.40f), ramp (z, 1.0f, -6.0f)), 0.05f); w.lathe ({ x, y - 0.03f, z }, { { t, 0.05f }, { t * 0.35f, 0.24f }, { t * 0.7f, 0.24f }, { 0.0f, 0.56f } }, 7); }
        for (int k = 0; k < 24; ++k) { const int layer = k / 8; const float z = layer == 0 ? -4.0f : layer == 1 ? -1.6f : 0.7f, b = band[2 - layer], span = 3.0f + 1.0f * (float) (2 - layer), x = std::fmod ((float) f.time * (0.10f + 0.04f * (float) layer) + 0.77f * (float) k, 2.0f * span) - span; w.flare ({ x, hill (x * 0.4f, z) + 0.18f + 0.25f * b * std::abs (std::sin ((float) k * 2.3f)), z + 0.1f * (float) (k % 4) }, 0.55f + 0.75f * b, scr::text.withAlpha (juce::jmin (0.55f, 0.75f * b))); }
        w.end (g); words (g, juce::String (s.decaySec, 1) + " s", Rect (a.getX() + 6.0f, a.getBottom() - 30.0f, 100.0f, 24.0f), 21.0f, scr::text, juce::Justification::centredLeft);
    }
};
} // namespace xazaui
