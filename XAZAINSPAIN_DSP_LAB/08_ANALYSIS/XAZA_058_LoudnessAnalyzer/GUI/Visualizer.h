// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Short-term loudness written around the clock, brightest at the sweep hand and fading behind it.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 270, "LOUDNESS RADAR: ONE TURN IS ONE MINUTE, THE DASHED CIRCLE IS THE TARGET" };

struct Scene
{
    std::vector<float> turn = std::vector<float> (180, -200.0f); int last = -1;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float now = p.engine.readings.shortTerm.load(), target = (float) p.currentTarget().lufs; const double t = std::fmod (f.time, 60.0); const int cur = (int) (t * 3.0) % 180; if (f.live) { if (cur != last) { last = cur; turn[(size_t) ((cur + 1) % 180)] = -200.0f; } turn[(size_t) cur] = now; } const Pt c = a.getCentre().translated (0, -8.0f); const float R = a.getWidth() * 0.44f; auto rad = [&] (float l) { return R * (0.24f + 0.76f * ramp (l, target - 18.0f, target + 9.0f)); };
        for (int k = 0; k < 4; ++k) ring (g, c, R * (0.24f + 0.76f * (float) k / 3.0f), 1.0f, scr::panelEdge); for (int k = 0; k < 12; ++k) line (g, polar (c, R * 0.24f, tau * (float) k / 12.0f), polar (c, R, tau * (float) k / 12.0f), 0.8f, scr::panelEdge);
        for (int i = 0; i < 180; ++i) { const float l = turn[(size_t) i]; if (l < -100.0f) continue; const float age = (float) ((cur - i + 180) % 180) / 180.0f; Path w; w.addPieSegment (disc (c, rad (l)), tau * (float) i / 180.0f, tau * ((float) i + 1.05f) / 180.0f, R * 0.24f / rad (l)); fill (g, w, (l > target + 1.0f ? scr::red : l > target - 1.0f ? scr::green : serB).withAlpha (0.95f - 0.75f * age)); }
        Path q, d; q.addEllipse (disc (c, rad (target))); const float dash[] = { 5.0f, 4.0f }; juce::PathStrokeType (1.6f).createDashedStroke (d, q, dash, 2); fill (g, d, scr::text); const float an = tau * (float) (t / 60.0); line (g, polar (c, R * 0.24f, an), polar (c, R + 4.0f, an), 2.4f, scr::text); dot (g, c, R * 0.22f, scr::panel); words (g, now < -100.0f ? "--" : juce::String (now, 1), disc (c, R * 0.22f), R * 0.15f, scr::text); words (g, juce::String (p.currentTarget().name).toUpperCase() + "  " + juce::String (juce::roundToInt (target)) + " LUFS", Rect (a.getWidth(), 16).withCentre ({ a.getCentreX(), a.getBottom() - 16.0f }), 12.0f, scr::dim);
    }
};
} // namespace xazaui
