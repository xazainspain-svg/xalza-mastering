// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Two buoys in water. Their ring spacing differs by the detune, so the crossing pattern drifts at the beating rate; the voice sets the height.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 220, "RIPPLES: TWO DETUNED COPIES OF YOUR VOICE CROSS LIKE WAVES" };

struct Scene
{
    World w;
    double pa = 0.0, pb = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); const float lev = 0.25f + 0.75f * f.level(), det = s.detuneCents / 30.0f, ka = 14.0f * (1.0f + 0.10f * det), kb = 14.0f * (1.0f - 0.10f * det), sep = 0.18f + 0.34f * s.width, dl = s.delayMs * 0.05f; pa += f.dt * 7.0 * (1.0 + 0.12 * det); pb += f.dt * 7.0 * (1.0 - 0.12 * det); float past[128]; for (int i = 0; i < 128; ++i) past[i] = ramp (f.ago ((float) i * 0.010f).out, -48.0f, -3.0f); w.begin (a, f, { .pitch = 0.86f, .yaw = 0.0f, .sway = 0.09f, .lift = -0.1f, .size = 1.10f }); const float D = w.ay * 1.12f; const V A { -sep, 0, -D * 0.28f }, B { sep, 0, D * 0.28f };
        auto wave = [&] (float x, float z) { const float da = std::hypot (x - A.x, z - A.z), db = std::hypot (x - B.x, z - B.z), va = past[juce::jmin (127, (int) (da * 28.0f))] / (1.0f + 0.7f * da), vb = past[juce::jmin (127, (int) (db * 28.0f))] / (1.0f + 0.7f * db); return std::pair<float, float> (0.15f * lev * (va * std::sin (da * ka - (float) pa) + vb * std::sin (db * kb - (float) pb - dl)), da / (da + db + 0.01f)); };
        const int nx = 52, nz = juce::jlimit (30, 100, (int) (52.0f * D)); w.set (serA, 1.0f, 0.10f); w.mesh (nx, nz, [&] (int i, int j) { const float x = 1.02f * (2.0f * (float) i / (float) (nx - 1) - 1.0f), z = D * (1.0f - 2.0f * (float) j / (float) (nz - 1)); return V { x, wave (x, z).first, z }; }, [&] (int i, int j) { const float x = 1.02f * (2.0f * (float) i / (float) (nx - 1) - 1.0f), z = D * (1.0f - 2.0f * (float) j / (float) (nz - 1)); const auto q = wave (x, z); const auto c = mix (serA, serB, q.second); return q.first > 0 ? mix (mix (c, scr::background, 0.30f), scr::text, unit (q.first * 5.0f)) : mix (mix (c, scr::background, 0.30f), scr::background, unit (-q.first * 6.0f)); });
        w.set (mix (scr::panel, serB, 0.3f), 0.3f); w.mesh (nx, 2, [&] (int i, int j) { const float x = 1.02f * (2.0f * (float) i / (float) (nx - 1) - 1.0f); return V { x, j ? wave (x, D).first : -0.35f, D }; }, nullptr); for (int i = 0; i < 2; ++i) { const V c = i == 0 ? A : B; const float y = wave (c.x + 0.02f, c.z).first; w.set (scr::text, 0.8f); w.torus ({ c.x, y + 0.05f, c.z }, 0.12f, 0.05f, 28, 10); w.set (i == 0 ? serA : serB, 1.0f, 0.2f); w.ball ({ c.x, y + 0.12f, c.z }, 0.11f); } w.end (g);
        for (int i = 0; i < 2; ++i) w.label (g, (i == 0 ? A : B) + V { 0, 0.30f, 0 }, i == 0 ? "L" : "R", 14.0f, scr::text, 0.0f, -4.0f); g.setColour (scr::background.withAlpha (0.8f)); g.fillRoundedRectangle (Rect (130, 20).withCentre ({ a.getCentreX(), a.getBottom() - 14.0f }), 5.0f); words (g, juce::String::charToString ((juce::juce_wchar) 0x00b1) + juce::String (s.detuneCents, 1) + " CENTS", Rect (130, 20).withCentre ({ a.getCentreX(), a.getBottom() - 14.0f }), 13.0f, scr::text);
    }
};
} // namespace xazaui
