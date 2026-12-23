// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Rings of 1 LU. New arrow every second and a half, at the distance between short-term loudness and target; high = too loud, low = too quiet.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 270, "THE ARROW LANDS CLOSER THE NEARER THE LOUDNESS IS TO THE TARGET" };

struct Scene
{
    World w;
    struct Arrow { float d, x; }; std::vector<Arrow> arrows; float age = 0.0f; juce::Random rnd { 49 };
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float off = juce::jlimit (-6.5f, 6.5f, p.meters().shortTermLufs.load() - value (p, "target")), u = 0.142f; age += f.dt; if (age > 1.5f && f.live) { age = 0.0f; arrows.push_back ({ off, (rnd.nextFloat() - 0.5f) * 0.5f * juce::jmin (2.0f, std::abs (off)) }); if (arrows.size() > 5) arrows.erase (arrows.begin()); }
        w.begin (a, f, { .pitch = 0.20f, .yaw = -0.45f, .sway = 0.25f }); const float low = -juce::jmin (1.55f, w.ay * 0.80f); w.ground (low, mix (scr::panel, scr::text, 0.12f), 0.25f); w.set (mix (scr::panelEdge, scr::green, 0.2f), 0.4f); for (float s : { -1.0f, 1.0f }) w.rod ({ s * 0.35f, 0.75f, -0.28f }, { s * 0.72f, low, 0.10f }, 0.05f); w.rod ({ 0, 0.8f, -0.30f }, { 0, low, -0.95f }, 0.05f);
        for (int k = 6; k > 0; --k) { w.set (k % 2 ? scr::red : mix (scr::background, juce::Colours::white, 0.85f), 0.25f); w.rod ({ 0, 0, -0.22f }, { 0, 0, -0.02f * (float) k + 0.10f }, u * (float) k); } w.set (scr::green, 0.8f, 0.2f); w.rod ({ 0, 0, 0 }, { 0, 0, 0.11f }, u * 0.35f);
        for (size_t i = 0; i < arrows.size(); ++i) { const bool last = i + 1 == arrows.size(); const float fly = last ? 1.0f - unit (age / 0.16f) : 0.0f, q = last ? std::sin (age * 60.0f) * 0.05f * std::exp (-age * 9.0f) : 0.0f; const V hit { u * arrows[i].x, u * arrows[i].d, 0.02f }, dir = unitOf ({ 0.10f + q, 0.12f + q, 1.0f }), s = hit + dir * (3.0f * fly), e = s + dir * 0.62f; w.set (mix (scr::green, scr::background, last ? 0.0f : 0.35f), 0.7f); w.rod (s, e, 0.016f); w.set (serA, 0.6f, last ? 0.2f : 0.0f); for (int k = 0; k < 3; ++k) { const float an = tau * (float) k / 3.0f; const V o { 0.10f * std::sin (an), 0.10f * std::cos (an), 0 }; w.quad (e - dir * 0.20f, e - dir * 0.17f + o, e + dir * 0.03f + o, e); } w.set (scr::text, 1.0f); w.rod (s + dir * 0.06f, s, 0.024f, 0.0f); }
        w.end (g); words (g, (off > 0 ? "+" : "") + juce::String (off, 1) + " LU", Rect (120, 20).withCentre ({ a.getCentreX(), a.getBottom() - 22.0f }), 18.0f, std::abs (off) < 1.0f ? scr::green : scr::text);
    }
};
} // namespace xazaui
