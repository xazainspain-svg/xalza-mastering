// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Comic panel. An onset leaves a burst whose spikes grow with the attack gain and whose core with the sustain gain; it fades while it moves left.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "EVERY HIT DRAWS ITS OWN BURST: SPIKES = ATTACK, BODY = SUSTAIN" };

struct Scene
{
    struct Burst { float x, spike, body, turn; int kind; }; std::vector<Burst> bursts; int seen = 0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float up = p.engine.meters.gainMaxDb.load(), down = p.engine.meters.gainMinDb.load(), v = a.getWidth() / 3.4f; if (f.hits != seen) { seen = f.hits; bursts.push_back ({ a.getRight() - 90.0f, 0.0f, 0.0f, (float) (seen * 37 % 10) * 0.1f, seen % 3 }); }
        for (auto& b : bursts) b.x -= v * f.dt * 0.8f; if (! bursts.empty()) { auto& b = bursts.back(); b.spike = juce::jmax (b.spike, unit ((f.outPeak + 42.0f) / 42.0f) * (0.65f + juce::jlimit (-0.4f, 0.6f, up / 14.0f))); b.body = juce::jmax (b.body, 0.8f * f.level() * (1.0f + juce::jlimit (-0.6f, 0.6f, down / 14.0f))); }
        for (int k = 0; k < 26; ++k) { const float y = a.getY() + (float) k * a.getHeight() / 26.0f; for (int i = 0; i < 40; ++i) if ((i + k) % 2 == 0) dot (g, { a.getX() + a.getWidth() * (float) i / 40.0f, y }, 1.0f + 1.6f * (float) k / 26.0f, scr::text.withAlpha (0.08f)); }
        auto star = [&] (Pt c, float r0, float r1, int n, float turn) { auto s = trace (n * 2, [&] (int i) { const float r = i % 2 ? r0 : r1 * (0.82f + 0.18f * std::sin ((float) i * 2.3f + turn * 9.0f)); const auto q = polar (c, r, turn + tau * (float) i / (float) (2 * n)); return Pt (c.x + (q.x - c.x) * 1.35f, q.y); }); s.closeSubPath(); return s; };
        for (const auto& b : bursts) { const float al = ramp (b.x, a.getX(), a.getX() + 160.0f), R = a.getHeight() * 0.62f * juce::jmin (1.0f, b.spike); const Pt c (b.x, a.getCentreY() + 5.0f); fill (g, star (c.translated (5, 5), R * 0.6f, R, 11, b.turn), scr::background.darker (0.8f).withAlpha (0.7f * al)); fill (g, star (c, R * 0.6f, R, 11, b.turn), scr::red.withAlpha (al)); const float r2 = R * juce::jlimit (0.12f, 0.62f, b.body); fill (g, star (c, r2 * 0.75f, r2 * 1.1f, 11, b.turn + 0.14f), serA.withAlpha (al)); const char* w[] = { "TAK!", "BAM!", "POW!" }; g.setFont (titleFont (juce::jmax (8.0f, R * 0.42f))); g.setColour (scr::background.darker (0.8f).withAlpha (al)); g.drawText (w[b.kind], disc (c, R), juce::Justification::centred, false); }
        std::erase_if (bursts, [&] (const Burst& b) { return b.x < a.getX() - 80.0f; });
    }
};
} // namespace xazaui
