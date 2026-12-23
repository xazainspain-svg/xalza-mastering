// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The speed of each car is the level its generator adds; the trail behind it grows with what the output gains.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "TWO CARS ON THE SAME CIRCUIT: *EVEN* AGAINST *ODD* HARMONICS" };

struct Scene
{
    World w;
    static std::vector<Colour> keys() { return { serA, serB }; }
    float pos[2] { 0.0f, 0.5f }, speed[2] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        w.begin (a, f, { .pitch = 0.62f, .yaw = 0.0f, .sway = 0.05f, .size = 0.94f }); w.base (-0.35f, 0.0f); const float R = 0.88f, L = w.ax * 0.90f - R, len = 4 * L + tau * R;
        auto lane = [&] (float u, float off, float y) { u = std::fmod (u + 2.0f, 1.0f) * len; const float r = R + off, half = 3.14159f * R; if (u < 2 * L) return std::pair<V, float> ({ -L + u, y, r }, 0.0f); u -= 2 * L; if (u < half) { const float q = u / R; return std::pair<V, float> ({ L + r * std::sin (q), y, r * std::cos (q) }, q); } u -= half; if (u < 2 * L) return std::pair<V, float> ({ L - u, y, -r }, 3.14159f); u -= 2 * L; const float q = 3.14159f + u / R; return std::pair<V, float> ({ -L + r * std::sin (q), y, r * std::cos (q) }, q); };
        auto band = [&] (float o0, float o1, float y, int n, Colour c) { w.set (c, 0.25f); w.mesh (n, 2, [&] (int i, int j) { return lane ((float) i / (float) n, j ? o1 : o0, y).first; }, nullptr, true, false); }; band (-0.33f, 0.33f, -0.33f, 96, mix (scr::panel, scr::text, 0.24f)); for (float s : { -1.0f, 1.0f }) w.set (scr::text, 0.4f), w.mesh (120, 2, [&] (int i, int j) { return lane ((float) i / 120.0f, s * (j ? 0.38f : 0.32f), j ? -0.29f : -0.32f).first; }, [&] (int i, int) { return i / 2 % 2 ? scr::red : scr::text; }, true, false);
        for (int i = 0; i < 70; ++i) w.hair (lane ((float) i / 70.0f, 0, -0.315f).first, lane (((float) i + 0.5f) / 70.0f, 0, -0.315f).first, 2.0f, scr::text.withAlpha (0.7f)); w.set (scr::text, 0.5f); for (int r = 0; r < 6; ++r) for (int c = 0; c < 2; ++c) { w.set ((r + c) % 2 ? scr::text : scr::background, 0.2f); w.quad ({ 0.12f * (float) c, -0.312f, R - 0.32f + 0.107f * (float) r }, { 0.12f * (float) (c + 1), -0.312f, R - 0.32f + 0.107f * (float) r }, { 0.12f * (float) (c + 1), -0.312f, R - 0.32f + 0.107f * (float) (r + 1) }, { 0.12f * (float) c, -0.312f, R - 0.32f + 0.107f * (float) (r + 1) }); }
        const float add = ramp (p.meters().colourDb.load(), -60.0f, -12.0f), mixes[] = { value (p, "evenMix") > 0.0f ? 0.25f + 0.75f * ramp (value (p, "even"), 0.0f, 24.0f) : 0.0f, value (p, "oddMix") > 0.0f ? 0.25f + 0.75f * ramp (value (p, "odd"), 0.0f, 24.0f) : 0.0f };
        for (int k = 0; k < 2; ++k)
        {
            speed[k] = ease (speed[k], add * mixes[k], f.dt, 0.25f); pos[k] = std::fmod (pos[k] + f.dt * 0.40f * speed[k], 1.0f); const float off = k == 0 ? 0.16f : -0.16f; const auto col = k == 0 ? serA : serB; for (int i = 1; i < 14; ++i) w.flare (lane (pos[k] - 0.004f * (float) i * (0.4f + speed[k]), off, -0.24f).first, 0.10f + 0.012f * (float) i, col.withAlpha (0.55f * speed[k] * (1.0f - (float) i / 14.0f)));
            const auto [c, an] = lane (pos[k], off, -0.20f); w.push(); w.move (c); w.rotY (an); w.set (col, 1.0f); w.box ({ 0, 0, 0 }, { 0.27f, 0.055f, 0.125f }, 0.04f); w.set (scr::background, 1.0f); w.box ({ -0.03f, 0.085f, 0 }, { 0.13f, 0.045f, 0.10f }, 0.04f); w.set (col, 0.8f); w.box ({ -0.25f, 0.10f, 0 }, { 0.03f, 0.015f, 0.14f }); w.set (scr::background.darker (0.6f), 0.4f); for (float x : { -0.17f, 0.17f }) for (float z : { -0.13f, 0.13f }) w.rod ({ x, -0.05f, z - 0.02f }, { x, -0.05f, z + 0.02f }, 0.062f); w.pop();
        }
        w.end (g); for (int k = 0; k < 2; ++k) w.label (g, { k == 0 ? -1.5f : 1.5f, -0.3f, 0 }, juce::String (k == 0 ? "EVEN " : "ODD ") + juce::String (juce::roundToInt (speed[k] * 100.0f)), 17.0f, k == 0 ? serA : serB);
    }
};
} // namespace xazaui
