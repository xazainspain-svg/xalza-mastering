// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// 8-bit screen on a 5 px grid: brightness = band level, descent = gain reduction of the band, score = short-term loudness.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "INVADERS: SIX BANDS COME DOWN WITH THE REDUCTION, THE CANNON FIRES ON EVERY HIT" };

struct Scene
{
    float gr[6] {}, shot = 0.0f; int seen = 0, aim = 0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        static const char* sprite[2][8] = { { "00100000100", "00010001000", "00111111100", "01101110110", "11111111111", "10111111101", "10100000101", "00011011000" }, { "00100000100", "10010001001", "10111111101", "11101110111", "11111111111", "01111111110", "00100000100", "01000000010" } };
        const float px = 4.0f; auto sq = [&] (float x, float y, float w, float h) { g.fillRect (std::floor (x / px) * px, std::floor (y / px) * px, w * px, h * px); }; const int n = juce::jmin (6, (int) p.meters().bandGrDb.size()); const float w = a.getWidth() / (float) n, ground = a.getBottom() - 18.0f;
        for (int k = 0; k < n; ++k)
        {
            gr[k] = ease (gr[k], ramp (-p.meters().bandGrDb[(size_t) k].load(), 0.0f, 9.0f), f.dt, 0.06f); const float v = Frame::mean (f.out, Frame::hz (8.0f * (float) k), Frame::hz (8.0f * (float) k + 7.0f)), x = a.getX() + w * ((float) k + 0.5f) - 5.5f * px + 8.0f * std::sin ((float) f.time * 1.5f), y = a.getY() + 20.0f + (ground - a.getY() - 72.0f) * gr[k]; g.setColour (hue (k + 1).withAlpha (0.25f + 0.75f * v)); const auto* s = sprite[((int) (f.time * 3.0) + k) & 1];
            for (int r = 0; r < 8; ++r) for (int c = 0; c < 11; ++c) if (s[r][c] == '1') sq (x + px * (float) c, y + px * (float) r, 1, 1); g.setColour (scr::panelEdge); for (int d = 0; d < 9; ++d) sq (a.getX() + w * ((float) k + 0.5f) + (float) (d - 4) * 8.0f, ground + 10.0f, 1, 1); g.setColour (hue (k + 1)); for (int d = 0; d < juce::roundToInt (v * 9.0f); ++d) sq (a.getX() + w * ((float) k + 0.5f) + (float) (d - 4) * 8.0f, ground + 10.0f, 1, 1);
        }
        if (f.hits != seen) { seen = f.hits; shot = 1.0f; aim = juce::roundToInt ((float) (n - 1) * unit (0.5f + 0.5f * std::sin ((float) seen * 2.3f))); } shot = juce::jmax (0.0f, shot - f.dt * 2.6f); const float cx = a.getX() + w * ((float) aim + 0.5f); g.setColour (scr::green); sq (cx - 4 * px, ground - 2 * px, 9, 2); sq (cx - px, ground - 4 * px, 3, 2); if (shot > 0.0f) { g.setColour (scr::text); sq (cx, ground - 6 * px - (1.0f - shot) * (a.getHeight() - 50.0f), 1, 3); }
        words (g, "SCORE " + juce::String (juce::jmax (0, juce::roundToInt ((p.meters().shortTermLufs.load() + 60.0f) * 100.0f))).paddedLeft ('0', 5), Rect (a.getRight() - 150.0f, a.getY() + 1.0f, 146.0f, 14.0f), 13.0f, scr::green, juce::Justification::centredRight);
    }
};
} // namespace xazaui
