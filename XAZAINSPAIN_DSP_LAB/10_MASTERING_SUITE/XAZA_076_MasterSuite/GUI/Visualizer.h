// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The master pulses with the output. Every module has its own orbit in processing order; a planet that is bypassed goes dark.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 240, "ORBIT: SIX MODULES AROUND THE MASTER, BRIGHTER THE MORE THEY WORK" };

struct Scene
{
    float w[7] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        auto& m = p.engine.meters; static const char* tag[] = { "", "EQ", "DYN", "MB", "SAT", "IMG", "LIM" }; float mb = 0.0f; for (auto& x : m.multiGrDb) mb = juce::jmax (mb, -x.load()); float eq = 0.0f; for (int i = 4; i < 46; ++i) eq = juce::jmax (eq, std::abs (f.gain[(size_t) i])); const float work[] = { 0.0f, ramp (eq, 0.0f, 6.0f), ramp (-m.dynGrDb.load(), 0.0f, 6.0f), ramp (mb, 0.0f, 6.0f), ramp (m.satColourDb.load(), -60.0f, -20.0f), unit (0.7f * (1.0f - f.corr)), ramp (-m.limGrDb.load(), 0.0f, 6.0f) }; const Pt c = a.getCentre().translated (0, 4.0f); const float Rx = a.getWidth() * 0.46f, st = (a.getHeight() * 0.42f) / 6.0f;
        for (int k = 0; k < 70; ++k) { juce::Random q (k * 77 + 5); dot (g, { a.getX() + q.nextFloat() * a.getWidth(), a.getY() + 16.0f + q.nextFloat() * (a.getHeight() - 16.0f) }, 0.5f + 0.6f * q.nextFloat(), scr::text.withAlpha (0.3f)); } const float core = 15.0f + 13.0f * f.level(); glow (g, c, core * 3.0f, scr::green.withAlpha (0.5f)); dot (g, c, core, scr::green);
        for (int s = 0; s < 6; ++s) { const int id = juce::jlimit (0, 6, (int) value (p, "slot" + juce::String (s + 1))); const float ry = 34.0f + st * (float) (s + 1), rx = Rx * (0.34f + 0.66f * (float) (s + 1) / 6.0f), an = (float) f.time * (0.62f - 0.07f * (float) s) + 1.9f * (float) s; g.setColour (scr::text.withAlpha (0.16f)); g.drawEllipse (Rect (2 * rx, 2 * ry).withCentre (c), 1.0f); if (id == 0) continue; const bool on = m.moduleMix[(size_t) id].load() > 0.5f; w[id] = ease (w[id], on ? work[id] : 0.0f, f.dt, 0.08f); const Pt q (c.x + rx * std::sin (an), c.y - ry * std::cos (an)); const float r = 11.0f + 6.0f * w[id]; const auto col = on ? hue (id) : scr::panelEdge; Path tail; for (int i = 0; i < 16; ++i) { const float t = an - 0.045f * (float) i; const Pt z (c.x + rx * std::sin (t), c.y - ry * std::cos (t)); if (i == 0) tail.startNewSubPath (z); else tail.lineTo (z); } ink (g, tail, 3.0f, col.withAlpha (0.12f + 0.45f * w[id])); if (on) glow (g, q, r * 2.4f, col.withAlpha (0.6f * w[id])); dot (g, q, r, on ? mix (scr::background, col, 0.55f + 0.45f * w[id]) : col); words (g, tag[id], disc (q, r + 4.0f), 10.5f, on ? scr::text : scr::dim); }
    }
};
} // namespace xazaui
