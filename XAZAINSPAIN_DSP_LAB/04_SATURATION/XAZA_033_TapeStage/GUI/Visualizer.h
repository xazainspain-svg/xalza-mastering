// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Tape transport: the reels turn with the chosen speed, the tape under the head carries the output wave and glows where it saturates.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 170, "THE LAST SECONDS, WRITTEN ON THE TAPE BETWEEN THE REELS" };

struct Scene
{
    double turn = 0.0;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        turn += f.dt * (value (p, "speed") > 0.5f ? 3.4 : 1.7); const float R = a.getHeight() * 0.40f, y0 = a.getBottom() - 26.0f; const Pt l (a.getX() + R + 34.0f, a.getCentreY() + 2.0f), r (a.getRight() - R - 34.0f, l.y); const float sat = ramp (p.meters().colourDb.load(), -56.0f, -12.0f);
        Path tape; tape.startNewSubPath (l.x - 4.0f, l.y + R * 0.86f); tape.lineTo (l.x + R + 26.0f, y0); tape.lineTo (r.x - R - 26.0f, y0); tape.lineTo (r.x + 4.0f, r.y + R * 0.86f); ink (g, tape, 5.0f, mix (scr::green, scr::background, 0.4f));
        for (int s = 0; s < 2; ++s) { const Pt c = s == 0 ? l : r; dot (g, c, R * (s == 0 ? 0.86f : 0.70f), mix (scr::green, scr::background, 0.45f)); for (int k = 0; k < 6; ++k) ring (g, c, R * (0.42f + 0.06f * (float) k), 0.7f, scr::background.withAlpha (0.4f)); ring (g, c, R, 3.0f, scr::text.withAlpha (0.75f)); for (int k = 0; k < 3; ++k) { const float an = (float) turn * (s == 0 ? 1.0f : 1.22f) + tau * (float) k / 3.0f; line (g, c, polar (c, R, an), 8.0f, scr::text.withAlpha (0.75f)); } dot (g, c, R * 0.27f, scr::text); dot (g, c, R * 0.10f, scr::background); }
        const float x0 = l.x + R + 34.0f, x1 = r.x - R - 34.0f, cy = a.getCentreY() - 6.0f, h = a.getHeight() * 0.27f; const int n = 150;
        for (int i = 0; i < n; ++i) { const auto& q = f.past[(size_t) (Frame::histN - n + i)]; const float v = std::pow (ramp (q.out, -48.0f, 0.0f), 1.2f), x = x0 + (x1 - x0) * (float) i / (float) (n - 1); g.setColour (mix (scr::green, scr::red, sat * v)); g.fillRoundedRectangle (x, cy - h * v - 0.8f, juce::jmax (1.5f, (x1 - x0) / (float) n * 0.6f), 2 * h * v + 1.6f, 1.0f); }
        const float hx = (x0 + x1) * 0.5f; for (int k = -1; k <= 1; ++k) { const Rect hd = Rect (30.0f, 18.0f).withCentre ({ hx + 48.0f * (float) k, y0 - 8.0f }); g.setColour (scr::text.withAlpha (0.8f)); g.fillRoundedRectangle (hd, 5.0f); g.setColour (k == 0 ? scr::red : scr::background); g.fillRect (hd.getCentreX() - 1.0f, hd.getY() + 3.0f, 2.0f, 13.0f); }
    }
};
} // namespace xazaui
