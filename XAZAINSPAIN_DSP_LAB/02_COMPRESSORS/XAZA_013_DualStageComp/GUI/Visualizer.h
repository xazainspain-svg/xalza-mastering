// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The signal is a bar on a conveyor; each press comes down by its own gain reduction and leaves the bar thinner.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "TWO PRESSES IN SERIES: STAGE 1, THEN STAGE 2" };

struct Scene
{
    float g1 = 0.0f, g2 = 0.0f, belt = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        g1 = ease (g1, -p.meters().stage1GrDb.load(), f.dt, 0.05f); g2 = ease (g2, -p.meters().stage2GrDb.load(), f.dt, 0.03f); belt += f.dt * 60.0f;
        const float floor = a.getBottom() - 26.0f, H = a.getHeight() - 74.0f, x1 = a.getX() + a.getWidth() * 0.33f, x2 = a.getX() + a.getWidth() * 0.67f, pw = 120.0f;
        const float h0 = 6.0f + H * f.inLevel(), h1 = juce::jmax (4.0f, h0 - 4.0f * g1), h2 = juce::jmax (3.0f, h1 - 4.0f * g2);
        Path bar; bar.startNewSubPath (a.getX(), floor); bar.lineTo (a.getX(), floor - h0); bar.lineTo (x1 - pw * 0.5f, floor - h0); bar.lineTo (x1 - pw * 0.4f, floor - h1); bar.lineTo (x2 - pw * 0.5f, floor - h1); bar.lineTo (x2 - pw * 0.4f, floor - h2); bar.lineTo (a.getRight(), floor - h2); bar.lineTo (a.getRight(), floor); bar.closeSubPath();
        g.setGradientFill (juce::ColourGradient (scr::green, a.getX(), 0, serA, a.getRight(), 0, false)); g.fillPath (bar);
        auto press = [&] (float x, float h, float gr, const char* name)
        {
            const float top = a.getY() + 18.0f, head = floor - h; g.setColour (scr::panelEdge.brighter (0.2f)); g.fillRect (x - 11.0f, top, 22.0f, head - top - 14.0f); for (float y = top + 4; y < head - 16; y += 7) { g.setColour (scr::background.withAlpha (0.5f)); g.fillRect (x - 11.0f, y, 22.0f, 2.0f); }
            g.setColour (scr::text.withAlpha (0.85f)); g.fillRoundedRectangle (x - pw * 0.45f, head - 16.0f, pw * 0.9f, 15.0f, 3.0f); g.setColour (scr::panelEdge); g.fillRect (x - pw * 0.6f, a.getY() + 14.0f, pw * 1.2f, 7.0f);
            words (g, juce::String (name) + "  " + juce::String (-gr, 1) + " dB", Rect (110, 14).withCentre ({ x + pw * 0.95f, a.getY() + 32.0f }), 11.0f, gr > 0.3f ? scr::red : scr::dim);
        };
        press (x1, h1, g1, "STAGE 1"); press (x2, h2, g2, "STAGE 2");
        g.setColour (scr::panelEdge); g.fillRect (a.getX(), floor, a.getWidth(), 4.0f); for (float x = a.getX() + 12.0f; x < a.getRight(); x += 34.0f) { ring (g, { x, floor + 13.0f }, 8.0f, 1.6f, scr::dim); line (g, { x, floor + 13.0f }, polar ({ x, floor + 13.0f }, 7.0f, belt * 0.12f), 1.4f, scr::dim); }
    }
};
} // namespace xazaui
