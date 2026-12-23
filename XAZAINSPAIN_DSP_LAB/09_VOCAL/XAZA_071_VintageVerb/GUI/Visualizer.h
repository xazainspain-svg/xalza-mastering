// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Red lamp matrix. New spectra enter at the top and sink; bass columns fade at the bass decay, the rest at the mid decay.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Left, 220, "LED WALL: THE TAIL FALLS LINE BY LINE; FEWER BITS, FEWER STEPS" };

struct Scene
{
    World w;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto s = p.settings(); w.begin (a, f, { .pitch = 0.06f, .yaw = -0.30f, .sway = 0.26f, .lift = -0.02f }); const float H = w.ay * 0.76f, dx = 0.122f; const int nx = 14, ny = juce::jlimit (8, 40, (int) (2.0f * H / dx)); const int steps = (int) s.bits == 0 ? 16 : (int) s.bits == 1 ? 6 : 4; w.base (-H - 0.14f, 0.55f); auto spot = [&] (float x, float y) { const float an = (x - 0.5f * (float) (nx - 1)) * 0.062f; return V { 1.95f * std::sin (an), H - dx * (y + 0.5f), 1.95f * (1.0f - std::cos (an)) - 0.1f }; };
        w.set (juce::Colour (0xff1a0507), 0.5f); w.mesh (16, 2, [&] (int i, int j) { auto q = spot ((float) i * 0.9333f - 0.5f, j ? -0.8f : (float) ny - 0.2f); q.z -= 0.03f; return q; }, nullptr); w.set (mix (scr::panelEdge, scr::text, 0.15f), 0.6f); for (float y : { -0.8f, (float) ny - 0.2f }) { std::vector<V> q; for (int i = 0; i < 16; ++i) q.push_back (spot ((float) i * 0.9333f - 0.5f, y)); w.tube (q, 0.035f, 8); } for (float x : { -0.6f, (float) nx - 0.4f }) w.rod (spot (x, -0.8f), spot (x, (float) ny - 0.2f), 0.035f);
        for (int y = 0; y < ny; ++y) for (int x = 0; x < nx; ++x) { const float b = 47.0f * ((float) x + 0.5f) / (float) nx, dec = b < Frame::bandAt (s.crossover) ? s.bassDecay : s.midDecay; float v = Frame::at (f.fall[(size_t) juce::jmin (Frame::fallN - 1, y)], b) * std::exp (-0.9f * (float) y * 0.10f / juce::jmax (0.2f, dec)); v = std::round (unit (v * 1.1f) * (float) steps) / (float) steps; const V c = spot ((float) x, (float) y); w.set (mix (juce::Colour (0xff4a0d0d), juce::Colour (0xffff4030), v), 0.8f, 0.10f + 0.90f * v); w.ball (c, 0.046f); if (v > 0.75f) w.flare (c + V { 0, 0, 0.04f }, 0.11f, juce::Colour (0xffff2a1e).withAlpha (0.35f)); }
        w.end (g); words (g, juce::String (s.midDecay, 1) + " s", Rect (a.getX() + 2.0f, a.getBottom() - 24.0f, 90.0f, 22.0f), 20.0f, juce::Colour (0xffff5a48), juce::Justification::centredLeft); words (g, "BASS " + juce::String (s.bassDecay, 1), Rect (a.getRight() - 100.0f, a.getBottom() - 22.0f, 98.0f, 18.0f), 13.0f, scr::text, juce::Justification::centredRight);
    }
};
} // namespace xazaui
