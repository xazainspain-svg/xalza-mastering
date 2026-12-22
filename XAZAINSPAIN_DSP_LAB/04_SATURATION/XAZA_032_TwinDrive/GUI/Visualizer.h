// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The speed of each car is the level its generator adds; the skid marks are what the output gains.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "TWO CARS ON THE SAME CIRCUIT: *EVEN* AGAINST *ODD* HARMONICS" };

struct Scene
{
    static std::vector<Colour> keys() { return { serA, serB }; }
    float pos[2] { 0.0f, 0.5f }, speed[2] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const Rect o = a.reduced (40.0f, 26.0f).translated (0, 5.0f); Path track; track.addRoundedRectangle (o, o.getHeight() * 0.5f); const float len = track.getLength(); ink (g, track, 42.0f, mix (scr::panel, scr::text, 0.14f)); { Path d; const float dash[] = { 10.0f, 9.0f }; juce::PathStrokeType (1.4f).createDashedStroke (d, track, dash, 2); fill (g, d, scr::text.withAlpha (0.55f)); }
        for (int r = 0; r < 6; ++r) for (int c = 0; c < 3; ++c) { g.setColour ((r + c) % 2 ? scr::text : scr::background); g.fillRect (o.getCentreX() + (float) c * 7.0f, o.getY() - 21.0f + 7.0f * (float) r, 7.0f, 7.0f); }
        const float add = ramp (p.meters().colourDb.load(), -60.0f, -12.0f), mixes[] = { value (p, "evenMix") > 0.0f ? 0.25f + 0.75f * ramp (value (p, "even"), 0.0f, 24.0f) : 0.0f, value (p, "oddMix") > 0.0f ? 0.25f + 0.75f * ramp (value (p, "odd"), 0.0f, 24.0f) : 0.0f };
        for (int k = 0; k < 2; ++k)
        {
            speed[k] = ease (speed[k], add * mixes[k], f.dt, 0.25f); pos[k] = std::fmod (pos[k] + f.dt * 0.55f * speed[k], 1.0f); const float side = k == 0 ? 9.0f : -9.0f; auto at = [&] (float u) { u = std::fmod (u + 1.0f, 1.0f) * len; const auto q = track.getPointAlongPath (u), n = track.getPointAlongPath (std::fmod (u + 2.0f, len)); const float an = std::atan2 (n.y - q.y, n.x - q.x); return std::pair<Pt, float> (Pt (q.x - side * std::sin (an), q.y + side * std::cos (an)), an); };
            const auto col = k == 0 ? serA : serB; for (int i = 1; i < 22; ++i) dot (g, at (pos[k] - 0.0065f * (float) i * (0.4f + speed[k])).first, 5.0f * (1.0f - (float) i / 24.0f), col.withAlpha (0.45f * speed[k])); const auto [c, an] = at (pos[k]); Path body, glass; body.addRoundedRectangle (-17, -8, 34, 16, 6); glass.addRoundedRectangle (-2, -6, 9, 12, 2); const auto t = juce::AffineTransform::rotation (an).translated (c); body.applyTransform (t); glass.applyTransform (t); fill (g, body, col); fill (g, glass, scr::background);
            words (g, juce::String (k == 0 ? "EVEN " : "ODD ") + juce::String (juce::roundToInt (speed[k] * 100.0f)), Rect (110, 22).withCentre ({ o.getCentreX() + (k == 0 ? -90.0f : 90.0f), o.getCentreY() }), 17.0f, col);
        }
    }
};
} // namespace xazaui
