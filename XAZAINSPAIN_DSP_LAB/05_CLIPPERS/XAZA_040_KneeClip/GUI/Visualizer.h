// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// A leg under load: thigh and shin carry the input peak; the joint folds by what the clipper takes off, softly or hard as the knee is set.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Left, 220, "THE KNEE BENDS WHEN THE PEAKS PUSH" };

struct Scene
{
    float load = 0.0f, bend = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float over = juce::jmax (0.0f, f.inPeak + value (p, "input") - value (p, "ceiling")), knee = unit (value (p, "knee") * 0.01f); load = ease (load, ramp (f.inPeak, -48.0f, 0.0f), f.dt, f.inPeak > -20.0f ? 0.03f : 0.15f); bend = ease (bend, ramp (over, 0.0f, 12.0f), f.dt, over > 0 ? 0.02f + 0.05f * knee : 0.12f);
        const float L = a.getHeight() * 0.32f; const Pt foot (a.getCentreX() - 20.0f, a.getBottom() - 34.0f); const float an = 0.12f + 0.80f * bend; const Pt joint (foot.x + L * std::sin (an), foot.y - L * std::cos (an)), hip (joint.x - L * std::sin (an * 1.1f), joint.y - L * std::cos (an * 1.1f)); const float w = 13.0f;
        g.setColour (scr::panelEdge); g.fillRect (a.getX() + 12.0f, foot.y + 12.0f, a.getWidth() - 24.0f, 3.0f); Path leg; leg.startNewSubPath (hip); leg.lineTo (joint); leg.lineTo (foot); leg.lineTo (foot.translated (40.0f, 3.0f)); leg = leg.createPathWithRoundedCorners (4.0f + 60.0f * knee); ink (g, leg, w * 2.0f + 6.0f, scr::text); ink (g, leg, w * 2.0f, scr::green); dot (g, joint, w * 0.72f, scr::text); dot (g, joint, w * 0.42f, scr::background); dot (g, hip, w * 0.42f, scr::background);
        for (int k = 0; k < 4; ++k) { Path arc; arc.addCentredArc (joint.x, joint.y, 24.0f + 7.0f * (float) k, 24.0f + 7.0f * (float) k, 0, halfPi - 0.6f, halfPi + 0.6f, true); ink (g, arc, 1.8f, scr::red.withAlpha (bend * (1.0f - 0.2f * (float) k))); }
        const float ws = 34.0f + 54.0f * load; const Rect mass = Rect (ws, ws * 0.62f).withCentre ({ hip.x, hip.y - ws * 0.31f - 14.0f }); g.setColour (scr::text); g.fillRoundedRectangle (mass, 6.0f); words (g, juce::String (juce::roundToInt (juce::jmax (-60.0f, f.ago (0.0f).in))), mass, ws * 0.3f, scr::background); words (g, "BENT " + juce::String (12.0f * bend, 1) + " dB", Rect (130, 14).withCentre ({ a.getCentreX(), a.getBottom() - 9.0f }), 11.0f, scr::dim);
    }
};
} // namespace xazaui
