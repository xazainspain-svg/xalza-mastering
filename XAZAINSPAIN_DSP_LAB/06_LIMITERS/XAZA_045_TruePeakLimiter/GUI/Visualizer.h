// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Range built from the last eight seconds. Behind, the input in fog; in front, the output, with snow where the limiter holds it.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "PEAKS AS SUMMITS: THE CEILING IS THE LINE NO MOUNTAIN CROSSES" };

struct Scene
{
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const float lim = value (p, "ceiling"), top = a.getY() + 38.0f, gain = value (p, "input"); auto y = [&] (float db) { return juce::jmap (juce::jlimit (-42.0f, 14.0f, db), -42.0f, 0.0f, a.getBottom(), top); }; g.setGradientFill (juce::ColourGradient (scr::green.withAlpha (0.20f), 0, a.getY(), scr::green.withAlpha (0.02f), 0, a.getBottom(), false)); g.fillRect (a.expanded (6.0f)); dot (g, { a.getRight() - 90.0f, a.getY() + 30.0f }, 15.0f, serA.withAlpha (0.85f));
        const int n = 60; auto range = [&] (bool out) { Path q; q.startNewSubPath (a.getX() - 8.0f, a.getBottom() + 8.0f); for (int i = 0; i < n; ++i) { float v = -90.0f; for (int k = 0; k < 4; ++k) { const auto& s = f.past[(size_t) (i * 4 + k)]; v = juce::jmax (v, out ? s.out : s.in + gain); } const float x = a.getX() + a.getWidth() * (float) i / (float) (n - 1); q.lineTo (x, y (v)); q.lineTo (x + a.getWidth() / (float) n * 0.5f, y (v - 5.0f - 5.0f * (float) ((i * 7) % 3))); } q.lineTo (a.getRight() + 8.0f, a.getBottom() + 8.0f); q.closeSubPath(); return q; };
        fill (g, range (false), mix (scr::panel, scr::text, 0.28f)); const auto front = range (true); g.setGradientFill (juce::ColourGradient (mix (scr::green, scr::background, 0.35f), 0, top, mix (scr::green, scr::background, 0.8f), 0, a.getBottom(), false)); g.fillPath (front); { const Graphics::ScopedSaveState s (g); g.reduceClipRegion (front); Path snow; snow.startNewSubPath (a.getX(), top - 40.0f); for (int i = 0; i <= 120; ++i) snow.lineTo (a.getX() + a.getWidth() * (float) i / 120.0f, y (lim - 5.0f) + (i % 2 ? 5.0f : -4.0f) + 3.0f * std::sin ((float) i * 1.7f)); snow.lineTo (a.getRight(), top - 40.0f); snow.closeSubPath(); fill (g, snow, juce::Colours::white.withAlpha (0.92f)); }
        ink (g, front, 1.0f, scr::text.withAlpha (0.4f)); Path d; const float dash[] = { 8.0f, 5.0f }; Path l; l.startNewSubPath (a.getX(), y (lim)); l.lineTo (a.getRight(), y (lim)); juce::PathStrokeType (1.4f).createDashedStroke (d, l, dash, 2); fill (g, d, scr::red); const Pt flag (a.getRight() - 30.0f, y (f.ago (0.0f).out)); line (g, flag, flag.translated (0, -20), 1.8f, scr::text); Path t; t.addTriangle (flag.x, flag.y - 20.0f, flag.x + 15.0f, flag.y - 15.0f, flag.x, flag.y - 10.0f); fill (g, t, scr::red);
    }
};
} // namespace xazaui
