// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Voxel arcade: brightness = band level, distance = gain reduction of the band, score = short-term loudness.
#pragma once
#include "Xaza3D.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "INVADERS: SIX BANDS COME CLOSER WITH THE REDUCTION, THE CANNON FIRES ON EVERY HIT" };

struct Scene
{
    World w;
    float gr[6] {}, shot = 0.0f; int seen = 0, aim = 0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        static const char* sprite[2][8] = { { "00100000100", "00010001000", "00111111100", "01101110110", "11111111111", "10111111101", "10100000101", "00011011000" }, { "00100000100", "10010001001", "10111111101", "11101110111", "11111111111", "01111111110", "00100000100", "01000000010" } };
        w.begin (a, f, { .pitch = 0.42f, .yaw = 0.0f, .sway = 0.07f }); w.ground (-0.85f, mix (scr::panel, scr::green, 0.12f), 0.25f, 0.5f); const int n = juce::jmin (6, (int) p.meters().bandGrDb.size()); const float px = 0.058f; auto X = [&] (int k) { return w.ax * 0.95f * (2.0f * ((float) k + 0.5f) / (float) n - 1.0f); };
        for (int k = 0; k < n; ++k)
        {
            gr[k] = ease (gr[k], ramp (-p.meters().bandGrDb[(size_t) k].load(), 0.0f, 9.0f), f.dt, 0.06f); const float v = Frame::mean (f.out, Frame::hz (8.0f * (float) k), Frame::hz (8.0f * (float) k + 7.0f)); w.push(); w.move ({ X (k) + 0.14f * std::sin ((float) f.time * 1.5f), 0.12f - 0.28f * gr[k] + 0.05f * std::sin ((float) f.time * 2.0f + (float) k), -1.3f + 1.5f * gr[k] }); w.rotY (0.35f * std::sin ((float) f.time * 0.8f + (float) k)); w.scale ({ 1.25f, 1.25f, 1.25f }); w.set (mix (mix (scr::panel, hue (k + 1), 0.35f), hue (k + 1), v), 0.5f, 0.15f + 0.35f * v); const auto* s = sprite[((int) (f.time * 3.0) + k) & 1];
            for (int r = 0; r < 8; ++r) for (int c = 0; c < 11;) { if (s[r][c] != '1') { ++c; continue; } int e = c; while (e < 11 && s[r][e] == '1') ++e; w.box ({ px * (0.5f * (float) (c + e) - 5.5f), px * (3.5f - (float) r), 0 }, { px * 0.5f * (float) (e - c) * 0.98f, px * 0.49f, px * 1.1f }); c = e; } w.pop();
            for (int d = 0; d < 9; ++d) { const bool on = d < juce::roundToInt (v * 9.0f); w.set (on ? hue (k + 1) : mix (scr::panelEdge, scr::panel, 0.4f), 0.5f, on ? 0.5f : 0.0f); w.box ({ X (k) + 0.13f * (float) (d - 4), -0.80f, 0.42f }, { 0.05f, 0.05f, 0.05f }); }
        }
        if (f.hits != seen) { seen = f.hits; shot = 1.0f; aim = juce::roundToInt ((float) (n - 1) * unit (0.5f + 0.5f * std::sin ((float) seen * 2.3f))); } shot = juce::jmax (0.0f, shot - f.dt * 2.6f); const V c { X (aim), -0.74f, 0.05f }; w.set (scr::green, 0.6f, 0.15f); w.box (c, { 0.27f, 0.075f, 0.13f }); w.box (c + V { 0, 0.12f, 0 }, { 0.10f, 0.06f, 0.09f }); w.box (c + V { 0, 0.17f, -0.12f }, { 0.03f, 0.03f, 0.14f }); if (shot > 0.0f) { const V b = c + V { 0, 0.17f + 0.8f * (1.0f - shot), -2.2f * (1.0f - shot) }; w.set (scr::text, 0.2f, 1.0f); w.box (b, { 0.03f, 0.03f, 0.12f }); w.flare (b, 0.3f, scr::text.withAlpha (0.5f)); }
        w.end (g); words (g, "SCORE " + juce::String (juce::jmax (0, juce::roundToInt ((p.meters().shortTermLufs.load() + 60.0f) * 100.0f))).paddedLeft ('0', 5), Rect (a.getRight() - 150.0f, a.getY() + 1.0f, 146.0f, 14.0f), 13.0f, scr::green, juce::Justification::centredRight);
    }
};
} // namespace xazaui
