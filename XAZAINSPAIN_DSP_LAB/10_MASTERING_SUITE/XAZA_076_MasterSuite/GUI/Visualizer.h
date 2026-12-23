// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The master pulses with the output. Every module has its own orbit in processing order; a planet that is bypassed goes dark.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 240, "ORBIT: SIX MODULES AROUND THE MASTER, BRIGHTER THE MORE THEY WORK" };

struct Scene
{
    World w;
    float act[7] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        auto& m = p.engine.meters; static const char* tag[] = { "", "EQ", "DYN", "MB", "SAT", "IMG", "LIM" }; float mb = 0.0f; for (auto& x : m.multiGrDb) mb = juce::jmax (mb, -x.load()); float eq = 0.0f; for (int i = 4; i < 46; ++i) eq = juce::jmax (eq, std::abs (f.gain[(size_t) i])); const float work[] = { 0.0f, ramp (eq, 0.0f, 6.0f), ramp (-m.dynGrDb.load(), 0.0f, 6.0f), ramp (mb, 0.0f, 6.0f), ramp (m.satColourDb.load(), -60.0f, -20.0f), unit (0.7f * (1.0f - f.corr)), ramp (-m.limGrDb.load(), 0.0f, 6.0f) };
        w.begin (a, f, { .pitch = 0.95f, .yaw = 0.0f, .sway = 0.12f, .size = 0.94f }); juce::Random q (7605); for (int k = 0; k < 90; ++k) { const V c { 3.2f * (q.nextFloat() - 0.5f), -1.5f - q.nextFloat(), 6.0f * (q.nextFloat() - 0.5f) }; w.hair (c, c + V { 0.012f, 0, 0 }, 1.0f + q.nextFloat(), scr::text.withAlpha (0.25f + 0.4f * q.nextFloat())); } const float core = 0.17f + 0.13f * f.level(); w.flare ({}, core * 3.4f, scr::green.withAlpha (0.55f)); w.set (scr::green, 0.4f, 0.75f); w.ball ({}, core); std::array<V, 7> where {}; std::array<bool, 7> used {}, lit {};
        for (int s = 0; s < 6; ++s)
        {
            const int id = juce::jlimit (0, 6, (int) value (p, "slot" + juce::String (s + 1))); const float u = (float) (s + 1) / 6.0f, rx = 0.28f + 0.60f * u, rz = 0.36f + (w.ay * 1.02f - 0.36f) * u, an = (float) f.time * (0.62f - 0.07f * (float) s) + 1.9f * (float) s, inc = 0.10f * std::sin (1.7f * (float) s); auto at = [&] (float t) { return V { rx * std::sin (t), inc * std::sin (t + (float) s), -rz * std::cos (t) }; }; std::vector<V> o; for (int i = 0; i < 64; ++i) o.push_back (at (tau * (float) i / 64.0f)); w.wire (o, 1.2f, scr::text.withAlpha (0.30f), true); if (id == 0) continue;
            const bool on = m.moduleMix[(size_t) id].load() > 0.5f; act[id] = ease (act[id], on ? work[id] : 0.0f, f.dt, 0.08f); const auto col = on ? hue (id) : scr::panelEdge; const V c = at (an); const float r = 0.095f + 0.055f * act[id]; std::vector<V> tail; for (int i = 0; i < 14; ++i) tail.push_back (at (an - 0.05f * (float) i)); w.set (col, 0.4f, 0.4f); w.tube (tail, [&] (int i) { return (0.012f + 0.035f * act[id]) * (1.0f - (float) i / 13.5f); }, nullptr, 6); w.set (on ? mix (scr::background, col, 0.60f + 0.40f * act[id]) : col, 0.6f, on ? 0.10f + 0.4f * act[id] : 0.0f); w.ball (c, r); if (on) w.flare (c, r * 2.4f, col.withAlpha (0.55f * act[id])); if (id % 2 == 0) { w.push(); w.move (c); w.rotZ (0.4f); w.rotX (0.3f); w.set (mix (col, scr::text, 0.4f), 0.6f); w.scale ({ 1, 0.15f, 1 }); w.torus ({}, r * 1.65f, r * 0.18f, 34, 6); w.pop(); } where[(size_t) id] = c; used[(size_t) id] = true; lit[(size_t) id] = on;
        }
        w.end (g); for (int id = 1; id < 7; ++id) if (used[(size_t) id]) w.label (g, where[(size_t) id], tag[id], 11.0f, lit[(size_t) id] ? scr::text : scr::dim, 0.0f, 20.0f);
    }
};
} // namespace xazaui
