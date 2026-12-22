// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Rings of 1 LU. New arrow every second and a half, at the distance between short-term loudness and target; high = too loud, low = too quiet.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 270, "THE ARROW LANDS CLOSER THE NEARER THE LOUDNESS IS TO THE TARGET" };

struct Scene
{
    struct Arrow { float d, x; }; std::vector<Arrow> arrows; float age = 0.0f; juce::Random rnd { 49 };
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const Pt c = a.getCentre().translated (0, 4.0f); const float R = a.getWidth() * 0.43f, u = R / 6.0f, off = juce::jlimit (-6.5f, 6.5f, p.meters().shortTermLufs.load() - value (p, "target")); for (int k = 6; k > 0; --k) { dot (g, c, u * (float) k, k % 2 ? mix (scr::red, scr::background, 0.05f) : mix (scr::background, juce::Colours::white, 0.85f)); ring (g, c, u * (float) k, 0.8f, scr::background.withAlpha (0.5f)); } dot (g, c, u * 0.35f, scr::green);
        age += f.dt; if (age > 1.5f && f.live) { age = 0.0f; arrows.push_back ({ off, (rnd.nextFloat() - 0.5f) * 0.5f * juce::jmin (2.0f, std::abs (off)) }); if (arrows.size() > 5) arrows.erase (arrows.begin()); }
        for (size_t i = 0; i < arrows.size(); ++i) { const bool last = i + 1 == arrows.size(); const float fly = last ? 1.0f - unit (age / 0.16f) : 0.0f; const Pt hit (c.x + u * arrows[i].x, c.y - u * arrows[i].d), tail = hit.translated (40.0f + 170.0f * fly, 26.0f + 90.0f * fly), tip = hit.translated (170.0f * fly * 0.9f, 90.0f * fly * 0.9f); const float al = last ? 1.0f : 0.35f + 0.1f * (float) i; line (g, tip.translated (3, 4), tail.translated (3, 4), 3.0f, juce::Colours::black.withAlpha (0.25f * al)); line (g, tip, tail, 3.0f, mix (scr::green, scr::background, 0.15f).withAlpha (al)); for (float s : { -1.0f, 1.0f }) line (g, tail, tail.translated (12.0f - 5.0f * s, 6.0f + 9.0f * s), 3.0f, serA.withAlpha (al)); dot (g, hit, 3.0f, scr::background.withAlpha (al)); }
        words (g, (off > 0 ? "+" : "") + juce::String (off, 1) + " LU", Rect (120, 20).withCentre ({ a.getCentreX(), a.getBottom() - 22.0f }), 18.0f, std::abs (off) < 1.0f ? scr::green : scr::text);
    }
};
} // namespace xazaui
