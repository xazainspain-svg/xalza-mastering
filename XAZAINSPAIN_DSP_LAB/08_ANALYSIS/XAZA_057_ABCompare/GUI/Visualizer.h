// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// The wing outline is the spectrum of each side, from the bass at the tail to the treble at the tip. The side being heard is filled.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 190, "BUTTERFLY: LEFT WING *A*, RIGHT WING *B*; EQUAL MIXES MAKE EQUAL WINGS" };

struct Scene
{
    static std::vector<Colour> keys() { return { scr::green, serA }; }
    float wa[48] {}, wb[48] {};
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const bool ref = p.engine.referencePresent.load(), b = value (p, "listen") > 0.5f; const float diff = ref ? p.engine.readB.shortTerm.load() - p.engine.readA.shortTerm.load() : 0.0f; for (int i = 0; i < 48; ++i) { const auto& own = f.in; wa[i] = ease (wa[i], own[(size_t) i], f.dt, 0.09f); wb[i] = ease (wb[i], ! ref ? 0.08f : b ? f.out[(size_t) i] : unit (own[(size_t) i] + diff / 72.0f), f.dt, 0.09f); }
        const Pt c (a.getCentreX(), a.getCentreY() + 12.0f); const float flap = 0.90f + 0.10f * std::sin ((float) f.time * 2.2f), H = a.getHeight() * 0.47f, W = juce::jmin (a.getWidth() * 0.46f, H * 4.6f); for (int side = 0; side < 2; ++side) { const float sg = side == 0 ? -1.0f : 1.0f; const auto* w = side == 0 ? wa : wb; const auto col = side == 0 ? scr::green : serA; auto at = [&] (int i, float k) { const float u = (float) i / 47.0f, an = tau * 0.5f * (0.90f - 0.80f * u), lobe = 0.62f + 0.38f * std::abs (std::cos (an * 1.0f + 0.15f)), r = k * (0.16f + 0.84f * w[i]) * lobe; return Pt (c.x + sg * (6.0f + W * r * std::sin (an) * flap), c.y - H * 1.5f * r * std::cos (an)); };
            for (int k = 3; k >= 1; --k) { Path q; q.startNewSubPath (c.x + sg * 4.0f, c.y + 10.0f); for (int i = 0; i < 48; ++i) q.lineTo (at (i, (float) k / 3.0f)); q.lineTo (c.x + sg * 4.0f, c.y - 10.0f); q.closeSubPath(); q = q.createPathWithRoundedCorners (5.0f); if ((side == 1) == b) fill (g, q, col.withAlpha (k == 3 ? 0.30f : 0.28f)); ink (g, q, k == 3 ? 2.2f : 1.0f, col.withAlpha (k == 3 ? 1.0f : 0.6f)); } for (int i = 3; i < 48; i += 5) line (g, { c.x + sg * 4.0f, c.y }, at (i, 1.0f), 1.0f, col.withAlpha (0.45f)); for (int i = 6; i < 46; i += 6) dot (g, at (i, 0.86f), 1.5f + 5.0f * w[i], (side == 1) == b ? scr::text : col.withAlpha (0.8f)); }
        g.setColour (scr::text); g.fillEllipse (Rect (9.0f, H * 1.0f).withCentre ({ c.x, c.y + 5.0f })); dot (g, { c.x, c.y - H * 0.56f }, 6.0f, scr::text); for (float s : { -1.0f, 1.0f }) { Path q; q.startNewSubPath (c.x, c.y - H * 0.6f); q.quadraticTo (c.x + s * 6.0f, c.y - H * 0.85f, c.x + s * 24.0f, c.y - H * 0.92f); ink (g, q, 1.6f, scr::text); }
        words (g, ref ? "B IS " + signedDb (diff) + " AGAINST A" : "NO REFERENCE ON THE SIDECHAIN", Rect (a.getRight() - 260.0f, a.getBottom() - 18.0f, 256.0f, 14.0f), 12.0f, scr::text, juce::Justification::centredRight);
    }
};
} // namespace xazaui
