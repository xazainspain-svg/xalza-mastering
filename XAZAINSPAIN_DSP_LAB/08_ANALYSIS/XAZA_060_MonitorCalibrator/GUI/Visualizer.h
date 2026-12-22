// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Each ring leaves with the level of its moment and arrives later; rings shrink where the correction cuts and grow where it adds.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 180, "FLOOR PLAN: WAVES LEAVE THE SPEAKERS AND MEET AT THE CHAIR" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const Rect room = a.withTrimmedTop (18.0f).withSizeKeepingCentre (juce::jmin (a.getWidth(), 760.0f), a.getHeight() - 22.0f).translated (0, 8.0f); g.setColour (mix (scr::background, scr::green, 0.07f)); g.fillRect (room); { const Graphics::ScopedSaveState s (g); g.reduceClipRegion (room.toNearestInt()); const float gap = 22.0f; for (int side = 0; side < 2; ++side) { const Pt c (room.getX() + 58.0f, side == 0 ? room.getY() + 30.0f : room.getBottom() - 30.0f); for (int k = 0; k < 30; ++k) { const float R = gap * ((float) k + std::fmod ((float) f.time * 3.4f, 1.0f)), v = ramp (f.ago (R / 240.0f).out, -48.0f, 0.0f); ring (g, c, R, 0.8f + 2.8f * v, (side == 0 ? serA : serB).withAlpha (v * juce::jmax (0.0f, 0.75f - R / 900.0f))); } } }
        g.setColour (scr::text); g.drawRect (room, 3.0f); for (int side = 0; side < 2; ++side) { const Pt c (room.getX() + 46.0f, side == 0 ? room.getY() + 30.0f : room.getBottom() - 30.0f); Path q; q.addRectangle (-16.0f, -13.0f, 24.0f, 26.0f); q.addQuadrilateral (8, -8, 15, -12, 15, 12, 8, 8); q.applyTransform (juce::AffineTransform::rotation (side == 0 ? 0.32f : -0.32f).translated (c)); fill (g, q, side == 0 ? serA : serB); }
        const Pt ear (room.getX() + room.getWidth() * 0.52f, room.getCentreY()); Path tri; tri.addTriangle (room.getX() + 58.0f, room.getY() + 30.0f, room.getX() + 58.0f, room.getBottom() - 30.0f, ear.x, ear.y); Path d; const float dash[] = { 3.0f, 5.0f }; juce::PathStrokeType (1.0f).createDashedStroke (d, tri, dash, 2); fill (g, d, scr::dim); g.setColour (mix (scr::panel, scr::text, 0.2f)); g.fillRoundedRectangle (Rect (30, 46).withCentre (ear.translated (8, 0)), 9.0f); dot (g, ear, 11.0f, scr::text); Path nose; nose.addTriangle (ear.x - 15.0f, ear.y, ear.x - 8.0f, ear.y - 5.0f, ear.x - 8.0f, ear.y + 5.0f); fill (g, nose, scr::text);
        const bool on = value (p, "enabled") > 0.5f; const float x0 = ear.x + 60.0f, w = (room.getRight() - x0 - 18.0f) / 48.0f; for (int i = 0; i < 48; ++i) { const float dB = on ? f.gain[(size_t) i] : 0.0f, h = juce::jlimit (-1.0f, 1.0f, dB / 9.0f) * (room.getHeight() * 0.4f); g.setColour (h > 0 ? scr::green : scr::red); g.fillRect (x0 + w * (float) i, room.getCentreY() - juce::jmax (h, 0.0f), w * 0.7f, juce::jmax (1.5f, std::abs (h))); } words (g, "CORRECTION", Rect (x0, room.getBottom() - 18.0f, 100.0f, 13.0f), 10.5f, scr::dim, juce::Justification::centredLeft);
    }
};
} // namespace xazaui
