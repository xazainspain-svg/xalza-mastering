// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// A mechanical leg under load: the weight is the input peak; the joint folds by what the clipper takes off, softly or hard as the knee is set.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Left, 220, "THE KNEE BENDS WHEN THE PEAKS PUSH" };

struct Scene
{
    World w;
    float load = 0.0f, bend = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float over = juce::jmax (0.0f, f.inPeak + value (p, "input") - value (p, "ceiling")), knee = unit (value (p, "knee") * 0.01f); load = ease (load, ramp (f.inPeak, -48.0f, 0.0f), f.dt, f.inPeak > -20.0f ? 0.03f : 0.15f); bend = ease (bend, ramp (over, 0.0f, 12.0f), f.dt, over > 0 ? 0.02f + 0.05f * knee : 0.12f);
        w.begin (a, f, { .pitch = 0.18f, .yaw = -0.3f, .sway = 0.35f }); const float low = -juce::jmin (1.65f, w.ay * 0.78f), L = juce::jmin (1.12f, w.ay * 0.46f), an = 0.12f + 0.80f * bend; w.ground (low, mix (scr::panel, scr::text, 0.12f), 0.35f); const V foot { -0.22f, low + 0.22f, 0 }, joint { foot.x + L * std::sin (an), foot.y + L * std::cos (an), 0 }, hip { joint.x - L * std::sin (an * 1.1f), joint.y + L * std::cos (an * 1.1f), 0 };
        const auto steel = mix (scr::text, scr::panel, 0.15f); w.set (steel, 0.8f); w.box ({ foot.x + 0.16f, low + 0.07f, 0 }, { 0.42f, 0.07f, 0.22f }, 0.05f); w.ball (foot, 0.13f); for (float z : { -0.17f, 0.17f }) { w.set (scr::green, 0.9f); w.rod (foot + V { 0, 0, z }, joint + V { 0, 0, z }, 0.10f, 0.13f); w.rod (joint + V { 0, 0, z * 0.4f }, hip + V { 0, 0, z * 0.4f }, 0.13f, 0.10f); }
        const float r = 0.17f + 0.13f * knee; w.set (steel, 1.0f); w.rod (joint - V { 0, 0, 0.30f }, joint + V { 0, 0, 0.30f }, r); w.set (mix (scr::panelEdge, scr::red, bend), 0.8f, bend); w.rod (joint + V { 0, 0, 0.29f }, joint + V { 0, 0, 0.33f }, r * 0.6f); w.flare (joint, 0.7f, scr::red.withAlpha (0.55f * bend)); const V m = between (foot, joint, 0.45f), n = between (joint, hip, 0.5f), back { -0.24f, 0, 0 }; w.set (steel, 1.0f); w.rod (m + back, between (m, n, 0.6f) + back, 0.055f); w.set (scr::panelEdge, 0.7f); w.rod (between (m, n, 0.4f) + back, n + back, 0.085f);
        const float q = 0.30f + 0.38f * load; w.set (steel, 0.9f); w.ball (hip, 0.13f); w.rod (hip, hip + V { 0, 0.2f, 0 }, 0.07f); w.set (mix (scr::panelEdge, scr::text, 0.25f), 0.9f); for (int k = 0; k < 3; ++k) w.lathe (hip + V { 0, 0.18f + q * 0.36f * (float) k, 0 }, { { 0.0f, 0.0f }, { q * 0.94f, 0.0f }, { q, 0.03f }, { q, q * 0.30f }, { q * 0.94f, q * 0.33f }, { 0.0f, q * 0.33f } }, 34);
        w.end (g); w.label (g, hip + V { 0, 0.18f + q * 0.55f, q }, juce::String (juce::roundToInt (juce::jmax (-60.0f, f.ago (0.0f).in))) + " dB", 14.0f, scr::text); words (g, "BENT " + juce::String (12.0f * bend, 1) + " dB", Rect (130, 14).withCentre ({ a.getCentreX(), a.getBottom() - 9.0f }), 11.0f, scr::dim);
    }
};
} // namespace xazaui
