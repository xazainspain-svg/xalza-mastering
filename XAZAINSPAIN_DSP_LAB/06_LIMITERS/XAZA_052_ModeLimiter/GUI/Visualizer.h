// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Attitude indicator. The horizon stands level at -14 LUFS short-term and centred stereo.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 270, "FLIGHT DECK: PITCH = LOUDNESS, ROLL = STEREO BALANCE, LEFT TAPE = REDUCTION" };

struct Scene
{
    float pitch = 0.0f, roll = 0.0f, gr = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float lufs = p.meters().shortTermLufs.load(); pitch = ease (pitch, juce::jlimit (-14.0f, 14.0f, lufs + 14.0f), f.dt, 0.25f); roll = ease (roll, juce::jlimit (-0.7f, 0.7f, f.balance * 1.6f), f.dt, 0.3f); gr = ease (gr, -p.meters().grDb.load(), f.dt, 0.05f); const Pt c = a.getCentre().translated (0, 4.0f); const float R = a.getWidth() * 0.35f, u = R / 16.0f;
        { const Graphics::ScopedSaveState s (g); Path clip; clip.addEllipse (disc (c, R)); g.reduceClipRegion (clip); g.addTransform (juce::AffineTransform::rotation (roll, c.x, c.y).translated (0, 0)); const float h = c.y + pitch * u; g.setColour (mix (scr::background, serB, 0.65f)); g.fillRect (c.x - 2 * R, c.y - 3 * R, 4 * R, h - c.y + 3 * R); g.setColour (mix (scr::background, scr::green, 0.55f)); g.fillRect (c.x - 2 * R, h, 4 * R, 4 * R); g.setColour (scr::text); g.fillRect (c.x - 2 * R, h - 1.0f, 4 * R, 2.0f); for (int k = -4; k <= 4; ++k) if (k != 0) { const float y = h - (float) k * 4.0f * u, w = k % 2 ? 14.0f : 26.0f; g.fillRect (c.x - w, y, 2 * w, 1.2f); words (g, juce::String (-14 + 4 * k), Rect (30, 12).withCentre ({ c.x + w + 18.0f, y }), 9.5f, scr::text); } }
        ring (g, c, R + 5.0f, 9.0f, mix (scr::panelEdge, scr::text, 0.15f)); for (int k = -3; k <= 3; ++k) line (g, polar (c, R + 1.0f, 0.35f * (float) k), polar (c, R + 9.0f, 0.35f * (float) k), k == 0 ? 3.0f : 1.6f, scr::text); const auto q = polar (c, R - 2.0f, roll); Path t; t.addTriangle (q, polar (c, R - 14.0f, roll - 0.07f), polar (c, R - 14.0f, roll + 0.07f)); fill (g, t, scr::red); Path wing; wing.startNewSubPath (c.x - 46.0f, c.y); wing.lineTo (c.x - 16.0f, c.y); wing.lineTo (c.x - 8.0f, c.y + 8.0f); wing.startNewSubPath (c.x + 46.0f, c.y); wing.lineTo (c.x + 16.0f, c.y); wing.lineTo (c.x + 8.0f, c.y + 8.0f); ink (g, wing, 4.0f, scr::red); dot (g, c, 3.0f, scr::red);
        const Rect tape (a.getX() + 4.0f, c.y - R, 15.0f, 2 * R); g.setColour (scr::panelEdge); g.fillRect (tape); g.setColour (scr::red); g.fillRect (tape.withHeight (tape.getHeight() * ramp (gr, 0.0f, 12.0f))); for (int k = 0; k <= 6; ++k) line (g, { tape.getX(), tape.getY() + tape.getHeight() * (float) k / 6.0f }, { tape.getX() + 7.0f, tape.getY() + tape.getHeight() * (float) k / 6.0f }, 1.0f, scr::text);
        words (g, lufs < -90.0f ? "-- LUFS" : juce::String (lufs, 1) + " LUFS", Rect (140, 22).withCentre ({ a.getCentreX(), c.y + R + 40.0f }), 20.0f, scr::text); words (g, "GR " + juce::String (-gr, 1) + " dB", Rect (120, 14).withCentre ({ a.getCentreX(), c.y + R + 62.0f }), 12.0f, scr::dim);
    }
};
} // namespace xazaui
