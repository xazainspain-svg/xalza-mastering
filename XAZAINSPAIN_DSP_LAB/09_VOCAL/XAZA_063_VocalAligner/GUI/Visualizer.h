// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Teeth of the *guide* and the dub; each tooth is tilted by the offset found there. Before aligning, the zipper stays open and moves with the live level.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Left, 220, "ZIP: THE SLIDER CLOSES BOTH TAKES WHERE THE DUB LANDS ON THE GUIDE" };

struct Scene
{
    float shut = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto& r = p.result(); const auto& cap = p.capture(); const bool ok = r.valid(); const int n = 30, first = cap.first.load(), last = cap.last.load(); const bool taken = first >= 0 && last > first; shut = ease (shut, ok ? unit (value (p, "amount") * 0.01f) : 0.0f, f.dt, 0.4f); const float top = a.getY() + 48.0f, h = (a.getHeight() - 66.0f) / (float) n, cx = a.getCentreX(), slide = shut * (float) n;
        Path tape[2]; for (int s = 0; s < 2; ++s) { const float sg = s == 0 ? -1.0f : 1.0f; for (int k = 0; k <= n; ++k) { const float open = juce::jlimit (0.0f, 1.0f, ((float) k - slide) / 9.0f), x = cx + sg * (9.0f + 52.0f * open * open); if (k == 0) tape[s].startNewSubPath (x, top); else tape[s].lineTo (x, top + h * (float) k); } auto cloth = tape[s]; cloth.lineTo (s == 0 ? a.getX() - 6.0f : a.getRight() + 6.0f, a.getBottom() + 6.0f); cloth.lineTo (s == 0 ? a.getX() - 6.0f : a.getRight() + 6.0f, top); cloth.closeSubPath(); fill (g, cloth, mix (scr::panel, s == 0 ? serB : scr::green, 0.26f)); ink (g, tape[s], 3.0f, s == 0 ? serB : scr::green); }
        for (int k = 0; k < n; ++k) for (int s = 0; s < 2; ++s) { const float sg = s == 0 ? -1.0f : 1.0f, open = juce::jlimit (0.0f, 1.0f, ((float) k - slide) / 9.0f), x = cx + sg * (9.0f + 52.0f * open * open); float lev = ramp (f.ago ((float) k * 0.12f).out, -48.0f, 0.0f), tilt = 0.0f; if (taken) { const int fr = first + (last - first) * k / n; lev = ramp (cap.level (s == 0 ? cap.guide : cap.dub, fr), -90.0f, -20.0f); if (ok && s == 1 && ! r.offset.empty()) tilt = juce::jlimit (-0.7f, 0.7f, 0.06f * r.offset[(size_t) juce::jlimit (0, (int) r.offset.size() - 1, (int) r.offset.size() * k / n)]) * (1.0f - shut); } Path t; t.addRoundedRectangle (-2.0f, -h * 0.24f, 12.0f, h * 0.48f, 2.0f); t.applyTransform (juce::AffineTransform::scale (-sg, 1.0f).rotated (tilt + sg * 0.5f * open).translated (x, top + h * ((float) k + (s == 0 ? 0.25f : 0.75f)))); fill (g, t, scr::text); g.setColour ((s == 0 ? serB : scr::green).withAlpha (0.9f)); const float bw = 34.0f * lev; g.fillRect (s == 0 ? x - 8.0f - bw : x + 8.0f, top + h * ((float) k + 0.3f), bw, h * 0.45f); }
        const Pt sl (cx, top + h * juce::jmin ((float) n - 1.0f, slide)); Path car; car.addRoundedRectangle (sl.x - 15.0f, sl.y - 12.0f, 30.0f, 26.0f, 7.0f); fill (g, car, mix (scr::text, scr::dim, 0.25f)); g.setColour (scr::text); g.drawRoundedRectangle (sl.x - 5.0f, sl.y + 2.0f, 10.0f, 34.0f, 4.0f, 3.0f); words (g, ok ? juce::String (juce::roundToInt (r.meanAbsMs)) + " ms CLOSED" : taken ? "READY TO ALIGN" : "NO TAKE YET", Rect (a.getWidth(), 15).withCentre ({ a.getCentreX(), a.getBottom() - 6.0f }), 12.0f, scr::text);
    }
};
} // namespace xazaui
