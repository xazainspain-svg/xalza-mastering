// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Glass valve: the filament follows the gain reduction at once, the plate keeps glowing with the memory of the opto cell.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Left, 210, "THE HEAT OF THE CELL: BRIGHT = REDUCTION, EMBERS = MEMORY" };

struct Scene
{
    float now = 0.0f, mem = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        now = ease (now, ramp (-p.meters().gainReductionDb.load(), 0.0f, 10.0f), f.dt, 0.05f); mem = ease (mem, unit (p.meters().memory.load()), f.dt, 0.1f);
        const float w = juce::jmin (a.getWidth() * 0.66f, a.getHeight() * 0.36f), h = w * 2.15f; const Rect tube = Rect (w, h).withCentre ({ a.getCentreX(), a.getCentreY() - 8.0f }); const Pt c (tube.getCentreX(), tube.getY() + h * 0.52f);
        glow (g, c, w * (0.7f + 0.8f * now), scr::green.withAlpha (0.12f + 0.45f * now)); glow (g, c, w * 0.75f, scr::red.withAlpha (0.55f * mem));
        Path glass; glass.startNewSubPath (tube.getX(), tube.getBottom()); glass.lineTo (tube.getX(), tube.getY() + w * 0.55f); glass.cubicTo (tube.getX(), tube.getY() + w * 0.1f, c.x - w * 0.12f, tube.getY() + w * 0.16f, c.x - w * 0.07f, tube.getY()); glass.lineTo (c.x + w * 0.07f, tube.getY()); glass.cubicTo (c.x + w * 0.12f, tube.getY() + w * 0.16f, tube.getRight(), tube.getY() + w * 0.1f, tube.getRight(), tube.getY() + w * 0.55f); glass.lineTo (tube.getRight(), tube.getBottom()); glass.closeSubPath();
        fill (g, glass, scr::text.withAlpha (0.06f)); const Rect plate = Rect (w * 0.56f, h * 0.46f).withCentre (c);
        g.setColour (mix (scr::panelEdge, scr::red, mem)); g.fillRoundedRectangle (plate, 4.0f); g.setColour (scr::background.withAlpha (0.8f)); g.fillRoundedRectangle (plate.reduced (w * 0.13f, h * 0.05f), 3.0f);
        for (int k = 0; k < 9; ++k) { const float y = plate.getY() + h * 0.07f + (float) k * h * 0.04f; line (g, { plate.getX() + w * 0.12f, y }, { plate.getRight() - w * 0.12f, y }, 1.0f, scr::text.withAlpha (0.28f)); }
        Path wire; for (int k = 0; k < 4; ++k) { const float x = c.x - w * 0.09f + w * 0.06f * (float) k; if (k == 0) wire.startNewSubPath (x, plate.getBottom() - h * 0.05f); else wire.lineTo (x, k % 2 ? plate.getY() + h * 0.07f : plate.getBottom() - h * 0.05f); if (k == 0) wire.lineTo (x, plate.getY() + h * 0.07f); else wire.lineTo (x, k % 2 ? plate.getBottom() - h * 0.05f : plate.getY() + h * 0.07f); }
        ink (g, wire, 5.0f + 6.0f * now, scr::green.withAlpha (0.15f + 0.3f * now)); ink (g, wire, 2.0f, mix (scr::green, juce::Colours::white, now)); ink (g, glass, 1.6f, scr::text.withAlpha (0.55f)); line (g, { tube.getX() + 8, tube.getY() + w * 0.6f }, { tube.getX() + 8, tube.getBottom() - 16 }, 3.0f, scr::text.withAlpha (0.16f));
        g.setColour (scr::panelEdge); g.fillRoundedRectangle (tube.getX() - 5, tube.getBottom(), w + 10, 22.0f, 4.0f); for (int k = 0; k < 6; ++k) g.fillRect (tube.getX() + w * (0.1f + 0.16f * (float) k) - 2, tube.getBottom() + 22, 4.0f, 11.0f);
        words (g, "MEMORY " + juce::String (juce::roundToInt (mem * 100)) + " %", Rect (120, 14).withCentre ({ a.getCentreX(), a.getBottom() - 9 }), 10.5f, scr::dim);
    }
};
} // namespace xazaui
