// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Envelopes of the last 8 s as two translucent panes; where they do not overlap, the compressor has been at work.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 140, "TWO SHEETS OF GLASS: *INPUT* BEHIND, *OUTPUT* IN FRONT" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto&)
    {
        const float cy = a.getCentreY() + 5.0f, h = a.getHeight() * 0.44f; auto pane = [&] (bool out)
        {
            Path p; auto y = [&] (int i) { const auto& q = f.past[(size_t) i]; return h * std::pow (ramp (out ? q.out : q.in, -48.0f, 0.0f), 1.3f) + 1.0f; }; const float dx = a.getWidth() / (float) (Frame::histN - 1);
            for (int i = 0; i < Frame::histN; ++i) { const Pt q (a.getX() + dx * (float) i, cy - y (i)); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); } for (int i = Frame::histN - 1; i >= 0; --i) p.lineTo (a.getX() + dx * (float) i, cy + y (i)); p.closeSubPath(); return p.createPathWithRoundedCorners (5.0f);
        };
        const auto back = pane (false), front = pane (true); fill (g, back, serB.withAlpha (0.28f)); ink (g, back, 1.0f, serB.withAlpha (0.7f)); g.setGradientFill (juce::ColourGradient (scr::green.withAlpha (0.55f), 0, cy - h, scr::green.withAlpha (0.18f), 0, cy + h, false)); g.fillPath (front); ink (g, front, 1.3f, scr::green);
        line (g, { a.getX(), cy }, { a.getRight(), cy }, 1.0f, scr::text.withAlpha (0.3f));
    }
};
} // namespace xazaui
