// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Two busts moved by the voice: guide on the left, dub on the right. The space between them is what is still different in time, pitch and level.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 220, "TWO SINGERS FACE TO FACE: THE CLOSER THE MATCH, THE CLOSER THEY STAND" };

struct Scene
{
    World w;
    float near1 = 0.0f, mouthA = 0.0f, mouthB = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto& r = p.result(); const bool ok = r.valid(); near1 = ease (near1, ok ? 1.0f : 0.0f, f.dt, 0.5f); mouthA = ease (mouthA, f.inLevel(), f.dt, 0.05f); mouthB = ease (mouthB, f.level(), f.dt, 0.05f); w.begin (a, f, { .pitch = 0.14f, .yaw = 0.0f, .sway = 0.45f, .lift = -0.35f }); const float fl = -0.80f; w.base (fl, 0.4f); const float gap = 0.07f + 0.14f * (1.0f - near1);
        // rows from crown to shoulders: height, front, back, half width, detail on the middle of the face
        static const float R1[][5] = { { 0.92f, -0.36f, -0.36f, 0.00f, 0 }, { 0.90f, -0.22f, -0.50f, 0.13f, 0 }, { 0.83f, -0.12f, -0.62f, 0.23f, 0 }, { 0.70f, -0.07f, -0.71f, 0.29f, 0 }, { 0.56f, -0.055f, -0.73f, 0.30f, 0.005f }, { 0.48f, -0.075f, -0.72f, 0.29f, 0.02f }, { 0.38f, -0.075f, -0.70f, 0.27f, 0.07f }, { 0.28f, -0.075f, -0.67f, 0.26f, 0.13f }, { 0.24f, -0.08f, -0.65f, 0.25f, 0.03f }, { 0.18f, -0.08f, -0.63f, 0.24f, 0.045f }, { 0.135f, -0.09f, -0.61f, 0.23f, 0.02f }, { 0.09f, -0.09f, -0.60f, 0.22f, 0.045f }, { 0.00f, -0.12f, -0.57f, 0.19f, 0.045f }, { -0.07f, -0.22f, -0.55f, 0.15f, 0 }, { -0.22f, -0.30f, -0.56f, 0.13f, 0 }, { -0.42f, -0.27f, -0.60f, 0.16f, 0 }, { -0.54f, -0.16f, -0.70f, 0.36f, 0 }, { -0.80f, -0.10f, -0.74f, 0.44f, 0 } };
        for (int s = 0; s < 2; ++s)
        {
            const float sg = s == 0 ? 1.0f : -1.0f, m = s == 0 ? mouthA : mouthB; const auto col = s == 0 ? serB : scr::green; w.push(); w.move ({ -sg * gap, 0.012f * std::sin ((float) f.time * 2.0f + (float) s), 0 }); w.rotZ (sg * 0.05f * m); const int nu = 40; w.set (col, 0.55f); w.mesh (nu, 18, [&] (int i, int j) { const auto& q = R1[j]; const float an = tau * (float) i / (float) nu - 3.14159f, cx = (q[1] + q[2]) * 0.5f, hx = (q[1] - q[2]) * 0.5f, drop = j >= 10 && j <= 12 ? 0.10f * m : 0.0f, bump = q[4] * std::exp (-an * an * (j == 7 || j == 6 ? 26.0f : 9.0f)); return V { sg * (cx + hx * std::cos (an) + bump), q[0] - drop, q[3] * std::sin (an) }; }, nullptr, true, false);
            w.set (scr::background, 0.3f); w.blob ({ sg * (-0.055f), 0.155f - 0.04f * m, 0 }, { 0.05f, 0.012f + 0.055f * m, 0.075f }, 14, 8); for (float z : { -1.0f, 1.0f }) { w.set (juce::Colours::white, 1.0f); w.ball ({ sg * (-0.115f), 0.40f, z * 0.125f }, 0.045f); w.set (juce::Colours::black, 1.0f); w.ball ({ sg * (-0.082f), 0.40f, z * 0.125f }, 0.024f); w.set (mix (col, scr::background, 0.45f), 0.3f); w.rod ({ sg * (-0.07f), 0.485f, z * 0.05f }, { sg * (-0.12f), 0.49f, z * 0.20f }, 0.018f); w.set (mix (col, scr::background, 0.18f), 0.4f); w.blob ({ sg * (-0.42f), 0.34f, z * 0.27f }, { 0.055f, 0.09f, 0.03f }, 14, 9); } w.pop();
        }
        for (int k = 0; k < 5; ++k) { const float u = std::fmod ((float) f.time * 0.8f + (float) k * 0.2f, 1.0f); std::vector<V> q; for (int i = 0; i < 30; ++i) { const float an = tau * (float) i / 30.0f; q.push_back ({ (gap + 0.02f) * u * std::sin (an), 0.13f + 0.30f * u * std::cos (an), 0.25f * u * std::sin (an) }); } w.wire (q, 1.8f, scr::text.withAlpha ((1.0f - u) * 0.8f * f.level()), true); } w.end (g);
        const float bh = juce::jmin (36.0f, a.getHeight() * 0.09f), y0 = a.getBottom() - 3.0f * bh - 4.0f; const char* names[] = { "TIME", "PITCH", "LEVEL" }; const float v[] = { ok ? r.meanAbsMs : 0.0f, ok ? r.meanAbsCents : 0.0f, ok ? r.meanAbsDb : 0.0f }, full[] = { 120.0f, 100.0f, 12.0f }; const char* un[] = { " ms", " cents", " dB" }; for (int k = 0; k < 3; ++k) { const float y = y0 + bh * (float) k; words (g, names[k], Rect (a.getX() + 6.0f, y, 60.0f, 15.0f), 12.0f, scr::text, juce::Justification::centredLeft); words (g, ok ? (k == 2 ? juce::String (v[k], 1) : juce::String (juce::roundToInt (v[k]))) + un[k] : "--", Rect (a.getRight() - 96.0f, y, 90.0f, 15.0f), 13.0f, scr::text, juce::Justification::centredRight); g.setColour (scr::panelEdge); g.fillRoundedRectangle (a.getX() + 6.0f, y + 19.0f, a.getWidth() - 12.0f, 6.0f, 3.0f); g.setColour (hue (k)); g.fillRoundedRectangle (a.getX() + 6.0f, y + 19.0f, (a.getWidth() - 12.0f) * unit (v[k] / full[k]), 6.0f, 3.0f); }
    }
};
} // namespace xazaui
