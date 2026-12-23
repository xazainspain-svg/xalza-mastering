// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Comic letters in relief. An onset leaves a burst whose spikes grow with the attack gain and whose core with the sustain gain.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "EVERY HIT DRAWS ITS OWN BURST: SPIKES = ATTACK, BODY = SUSTAIN" };

struct Scene
{
    World w;
    struct Burst { float x, spike, body, turn; int kind; }; std::vector<Burst> bursts; int seen = 0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float up = p.engine.meters.gainMaxDb.load(), down = p.engine.meters.gainMinDb.load(); w.begin (a, f, { .pitch = 0.16f, .yaw = 0.0f, .sway = 0.08f }); w.base (-1.05f, 0.0f); if (f.hits != seen) { seen = f.hits; bursts.push_back ({ w.ax * 0.84f, 0.0f, 0.0f, (float) (seen * 37 % 10) * 0.1f, seen % 3 }); }
        for (auto& b : bursts) b.x -= w.ax * 0.47f * f.dt; if (! bursts.empty()) { auto& b = bursts.back(); b.spike = juce::jmax (b.spike, unit ((f.outPeak + 42.0f) / 42.0f) * (0.65f + juce::jlimit (-0.4f, 0.6f, up / 14.0f))); b.body = juce::jmax (b.body, 0.8f * f.level() * (1.0f + juce::jlimit (-0.6f, 0.6f, down / 14.0f))); }
        for (int k = 0; k < 9; ++k) for (int i = 0; i < 44; ++i) if ((i + k) % 2 == 0) { w.set (mix (scr::panel, scr::text, 0.12f), 0.2f); w.plate ({ w.ax * (-1.05f + 2.1f * (float) i / 43.0f), -1.0f + 0.25f * (float) k, -0.75f }, { 0, 0, 1 }, 0.03f + 0.008f * (float) k, 8); }
        auto star = [] (float r0, float r1, int n, float turn) { auto s = trace (n * 2, [&] (int i) { const float r = i % 2 ? r0 : r1 * (0.82f + 0.18f * std::sin ((float) i * 2.3f + turn * 9.0f)); const auto q = polar ({}, r, turn + tau * (float) i / (float) (2 * n)); return Pt (q.x * 1.3f, q.y); }); s.closeSubPath(); return s; };
        for (const auto& b : bursts) { const float R = 1.12f * juce::jmin (1.0f, b.spike) * ramp (b.x, -w.ax * 1.05f, -w.ax * 0.8f), r2 = R * juce::jlimit (0.2f, 0.62f, b.body); if (R < 0.05f) continue; w.push(); w.move ({ b.x, 0.0f, 0 }); w.rotY (0.35f * std::sin (b.x * 0.7f)); w.set (scr::red, 0.6f); w.slab (star (R * 0.6f, R, 11, b.turn), 0.22f); w.move ({ 0, 0, 0.16f }); w.set (serA, 0.6f); w.slab (star (r2 * 0.75f, r2 * 1.1f, 11, b.turn + 0.14f), 0.16f); w.move ({ 0, 0, 0.14f }); w.rotZ (0.12f); w.set (scr::background.darker (0.5f), 0.9f); const char* t[] = { "TAK!", "BAM!", "POW!" }; w.letters (t[b.kind], juce::jmax (0.15f, R * 0.68f), 0.05f); w.pop(); }
        std::erase_if (bursts, [&] (const Burst& b) { return b.x < -w.ax * 1.05f; }); w.end (g);
    }
};
} // namespace xazaui
