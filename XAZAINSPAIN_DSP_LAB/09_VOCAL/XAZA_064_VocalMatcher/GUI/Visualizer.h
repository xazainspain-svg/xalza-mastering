// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Profiles drawn by the voice: *guide* on the left, dub on the right. The space between is what is still different in time, pitch and level.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Right, 220, "TWO SINGERS FACE TO FACE: THE CLOSER THE MATCH, THE CLOSER THEY STAND" };

struct Scene
{
    float near = 0.0f, mouthA = 0.0f, mouthB = 0.0f;
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const auto& r = p.result(); const bool ok = r.valid(); const float amount = 1.0f; near = ease (near, ok ? amount : 0.0f, f.dt, 0.5f); mouthA = ease (mouthA, f.inLevel(), f.dt, 0.05f); mouthB = ease (mouthB, f.level(), f.dt, 0.05f); const float H = juce::jmin (a.getHeight() * 0.40f, a.getWidth() * 1.15f), top = a.getY() + 74.0f, gap = 15.0f + 34.0f * (1.0f - near);
        static const float px[] = { -0.42f, -0.20f, -0.09f, -0.055f, -0.09f, -0.03f, 0.035f, -0.05f, -0.02f, -0.065f, -0.03f, -0.075f, -0.045f, -0.12f, -0.27f, -0.29f }, py[] = { 0.0f, 0.03f, 0.14f, 0.30f, 0.38f, 0.48f, 0.56f, 0.605f, 0.66f, 0.70f, 0.74f, 0.80f, 0.90f, 0.98f, 1.0f, 1.25f };
        for (int s = 0; s < 2; ++s) { const float sg = s == 0 ? 1.0f : -1.0f, m = s == 0 ? mouthA : mouthB; Path q; q.startNewSubPath (s == 0 ? a.getX() - 6.0f : a.getRight() + 6.0f, top); for (int i = 0; i < 16; ++i) { const float open = i >= 9 && i <= 13 ? 0.10f * m : 0.0f; q.lineTo (a.getCentreX() - sg * gap + sg * H * (px[i] - (i == 9 ? 0.10f * m : 0.0f)), top + H * (py[i] + open)); } q.lineTo (s == 0 ? a.getX() - 6.0f : a.getRight() + 6.0f, top + H * 1.32f); q.closeSubPath(); q = q.createPathWithRoundedCorners (11.0f); fill (g, q, s == 0 ? serB : scr::green); const Pt eye (a.getCentreX() - sg * (gap + H * 0.17f), top + H * 0.40f); dot (g, eye, 3.4f, scr::background); }
        for (int k = 0; k < 5; ++k) { const float u = std::fmod ((float) f.time * 0.8f + (float) k * 0.2f, 1.0f); Path w; w.addCentredArc (a.getCentreX(), top + H * 0.72f, gap * u, 26.0f * u, 0, 0, tau, true); ink (g, w, 1.6f, scr::text.withAlpha ((1.0f - u) * 0.8f * f.level())); }
        const float y0 = top + H * 1.32f + 26.0f, bh = (a.getBottom() - y0 - 14.0f) / 3.0f; const char* names[] = { "TIME", "PITCH", "LEVEL" }; const float v[] = { ok ? r.meanAbsMs : 0.0f, ok ? r.meanAbsCents : 0.0f, ok ? r.meanAbsDb : 0.0f }, full[] = { 120.0f, 100.0f, 12.0f }; const char* un[] = { " ms", " cents", " dB" }; for (int k = 0; k < 3; ++k) { const float y = y0 + bh * (float) k; words (g, names[k], Rect (a.getX() + 6.0f, y, 60.0f, 15.0f), 12.0f, scr::dim, juce::Justification::centredLeft); words (g, ok ? (k == 2 ? juce::String (v[k], 1) : juce::String (juce::roundToInt (v[k]))) + un[k] : "--", Rect (a.getRight() - 96.0f, y, 90.0f, 15.0f), 13.0f, scr::text, juce::Justification::centredRight); g.setColour (scr::panelEdge); g.fillRoundedRectangle (a.getX() + 6.0f, y + 19.0f, a.getWidth() - 12.0f, 6.0f, 3.0f); g.setColour (hue (k)); g.fillRoundedRectangle (a.getX() + 6.0f, y + 19.0f, (a.getWidth() - 12.0f) * unit (v[k] / full[k]), 6.0f, 3.0f); }
    }
};
} // namespace xazaui
