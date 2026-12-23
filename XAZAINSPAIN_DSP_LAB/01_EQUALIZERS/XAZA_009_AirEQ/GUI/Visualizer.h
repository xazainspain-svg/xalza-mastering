// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Dandelion: energy above 5 kHz at the output releases seeds; air added by the plug-in carries them further up.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "THE HIGHER THE TREBLE, THE MORE SEEDS TAKE OFF" };

struct Scene
{
    World w;
    struct Seed { V p; float vx, age; }; std::vector<Seed> seeds; juce::Random rnd { 9 }; float due = 0.0f;
    void umbrella (V c, V up, float r, float px, Colour col) { const V u = unitOf (cross (up, { 0.3f, 0.2f, 0.9f })), q = cross (up, u), tip = c + up * r; w.hair (c - up * r, c, px, col); for (int k = 0; k < 7; ++k) { const float an = tau * (float) k / 7.0f; w.hair (c, tip + (u * std::cos (an) + q * std::sin (an)) * (r * 0.85f), px, col); } w.set (mix (col.withAlpha (1.0f), scr::background, 0.3f), 0.5f); w.ball (c - up * r, 0.018f); }
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const float air = Frame::mean (f.out, 5000, 20000), lift = juce::jlimit (-6.0f, 12.0f, Frame::mean (f.gain, 8000, 20000)); w.begin (a, f, { .pitch = 0.22f, .yaw = 0.0f, .sway = 0.05f }); w.fog = 0.10f; w.ground (-1.0f, mix (scr::panel, scr::green, 0.18f)); const V head { -w.ax * 0.84f, 0.12f, 0.0f };
        due += f.live ? f.dt * (air * 34.0f + 14.0f * f.hit * air) : 0.0f; while (due > 1.0f) { due -= 1.0f; if (seeds.size() < 100) seeds.push_back ({ head + V { rnd.nextFloat() * 0.4f, (rnd.nextFloat() - 0.5f) * 0.6f, (rnd.nextFloat() - 0.5f) * 1.2f }, 1.1f + 1.9f * rnd.nextFloat(), 0.0f }); }
        std::vector<V> stem; for (int i = 0; i < 12; ++i) { const float t = (float) i / 11.0f; stem.push_back (head + V { -0.45f * t * t, -1.12f * t, 0.0f }); } w.set (scr::green, 0.3f); w.tube (stem, 0.03f, 8);
        for (int k = 0; k < 70; ++k) { const float y = 1.0f - 2.0f * ((float) k + 0.5f) / 70.0f, r = std::sqrt (1.0f - y * y), an = 2.39996f * (float) k + 0.1f * (float) f.time; const V d { r * std::sin (an), y, r * std::cos (an) }; umbrella (head + d * 0.40f, d, 0.20f + 0.10f * air, 0.9f, mix (scr::green, scr::text, 0.35f).withAlpha (0.65f)); } w.set (scr::green, 0.4f); w.ball (head, 0.14f);
        for (auto& s : seeds) { s.age += f.dt; s.p = s.p + V { s.vx * f.dt, (0.08f + 0.04f * lift + 0.25f * std::sin (s.age * 1.7f + s.vx * 60.0f)) * f.dt, 0.2f * std::cos (s.age * 1.3f + s.vx * 40.0f) * f.dt }; const float al = juce::jmin (1.0f, s.age * 3.0f) * unit ((w.ax - s.p.x) / 1.8f), t = 0.4f * std::sin (s.age * 2.0f + s.vx * 60.0f); umbrella (s.p, unitOf ({ t, 1.0f, 0.3f }), 0.15f, 1.1f, mix (scr::green, scr::text, 0.35f).withAlpha (0.95f * al)); }
        std::erase_if (seeds, [&] (const Seed& s) { return s.p.x > w.ax || std::abs (s.p.y) > 1.4f; }); w.end (g);
    }
};
} // namespace xazaui
