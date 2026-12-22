// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The character shows itself: mouth = output level, brows = gain reduction, blush = harmonics added, blink = onsets.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 150, "IT SINGS WITH THE OUTPUT AND FROWNS WITH THE REDUCTION" };

struct Scene
{
    float mouth = 0.0f, brow = 0.0f, blush = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        mouth = ease (mouth, f.level(), f.dt, 0.04f); brow = ease (brow, ramp (-p.meters().gainReductionDb.load(), 0.0f, 12.0f), f.dt, 0.06f); blush = ease (blush, ramp (f.addDb, -60.0f, -20.0f), f.dt, 0.15f);
        const Pt c (a.getCentreX(), a.getCentreY() + 4.0f); const float w = a.getWidth(), open = f.hit > 0.7f ? 0.15f : 1.0f;
        for (float s : { -1.0f, 1.0f })
        {
            const Pt e (c.x + s * w * 0.27f, c.y - 6.0f); glow (g, { c.x + s * w * 0.39f, c.y + 26.0f }, 56.0f, scr::red.withAlpha (0.65f * blush)); g.setColour (scr::text); g.fillEllipse (Rect (66.0f, 50.0f * open).withCentre (e)); if (open > 0.5f) { dot (g, e.translated (f.balance * 40.0f, 3.0f), 13.0f, scr::background); dot (g, e.translated (f.balance * 40.0f + 4.0f, -2.0f), 4.0f, scr::text); }
            Path b; b.startNewSubPath (e.x - 44.0f, e.y - 36.0f + (s > 0 ? 1.0f : -0.6f) * 16.0f * brow); b.quadraticTo (e.x, e.y - 48.0f + 14.0f * brow, e.x + 44.0f, e.y - 36.0f + (s < 0 ? 1.0f : -0.6f) * 16.0f * brow); ink (g, b, 9.0f, scr::green);
        }
        const float mw = w * (0.11f + 0.04f * mouth), mh = 3.0f + 46.0f * mouth; Path m; for (int i = 0; i <= 60; ++i) { const float u = (float) i / 60.0f; const Pt q (c.x - mw + 2 * mw * u, c.y + 14.0f - mh * std::sin (u * 3.1416f) * 0.75f + 14.0f * f.outL[(size_t) (i * 6)]); if (i == 0) m.startNewSubPath (q); else m.lineTo (q); } for (int i = 60; i >= 0; --i) { const float u = (float) i / 60.0f; m.lineTo (c.x - mw + 2 * mw * u, c.y + 14.0f + mh * std::sin (u * 3.1416f) + 14.0f * f.outR[(size_t) (i * 6)]); } m.closeSubPath();
        fill (g, m, scr::background.darker (0.5f)); { const Graphics::ScopedSaveState s (g); g.reduceClipRegion (m); g.setColour (scr::red); g.fillEllipse (Rect (mw * 1.3f, mh).withCentre ({ c.x, c.y + 18.0f + mh * 0.9f })); g.setColour (scr::text); g.fillRect (c.x - mw, c.y + 14.0f - mh, mw * 2, mh * 0.42f); } ink (g, m, 4.0f, scr::green);
    }
};
} // namespace xazaui
