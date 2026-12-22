// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Dandelion: energy above 5 kHz at the output releases seeds; air added by the plug-in carries them further up.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "THE HIGHER THE TREBLE, THE MORE SEEDS TAKE OFF" };

struct Scene
{
    struct Seed { float x, y, vx, age; }; std::vector<Seed> seeds; juce::Random rnd { 9 }; float due = 0.0f;
    static void umbrella (Graphics& g, Pt c, float r, float tilt, Colour col) { for (int k = -3; k <= 3; ++k) line (g, c, polar (c, r, tilt + 0.32f * (float) k), 0.9f, col); line (g, c, polar (c, -r * 1.1f, tilt), 0.9f, col); dot (g, polar (c, -r * 1.15f, tilt), 1.5f, col); }
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const float air = Frame::mean (f.out, 5000, 20000), lift = juce::jlimit (-6.0f, 12.0f, Frame::mean (f.gain, 8000, 20000));
        const Pt head (a.getX() + 88.0f, a.getY() + a.getHeight() * 0.48f); due += f.live ? f.dt * (air * 34.0f + 14.0f * f.hit * air) : 0.0f;
        while (due > 1.0f) { due -= 1.0f; if (seeds.size() < 110) seeds.push_back ({ head.x + rnd.nextFloat() * 20.0f, head.y + (rnd.nextFloat() - 0.5f) * 40.0f, 70.0f + 120.0f * rnd.nextFloat(), 0.0f }); }
        ink (g, trace (12, [&] (int i) { const float t = (float) i / 11.0f; return Pt (head.x - 26.0f * t * t, head.y + t * (a.getBottom() - head.y)); }), 2.2f, scr::green.withAlpha (0.8f));
        for (int k = 0; k < 26; ++k) umbrella (g, polar (head, 13.0f, tau * (float) k / 26.0f), 12.0f + 6.0f * air, tau * (float) k / 26.0f, scr::green.withAlpha (0.55f)); dot (g, head, 7.0f, scr::green);
        for (auto& s : seeds) { s.age += f.dt; s.x += s.vx * f.dt; s.y += (-6.0f - 2.6f * lift + 16.0f * std::sin (s.age * 1.7f + s.vx)) * f.dt; const float al = juce::jmin (1.0f, s.age * 3.0f) * unit ((a.getRight() - s.x) / 120.0f); umbrella (g, { s.x, s.y }, 9.0f, 0.4f * std::sin (s.age * 2.0f + s.vx), scr::green.withAlpha (0.9f * al)); }
        std::erase_if (seeds, [&] (const Seed& s) { return s.x > a.getRight() || s.y < a.getY() - 20 || s.y > a.getBottom() + 20; });
    }
};
} // namespace xazaui
