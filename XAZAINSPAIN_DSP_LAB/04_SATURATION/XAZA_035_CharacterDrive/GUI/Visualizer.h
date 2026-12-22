// XAZA XazaIdentityTypes.h - live scene of this plug-in.
// Four gum bubbles, one per personality; the one in use inflates with the level and its skin follows the output wave.
#pragma once
#include "XazaVisual.h"

namespace xazaui
{
inline constexpr Stage stage { Side::Bottom, 160, "BUBBLE GUM: SIZE = OUTPUT, WOBBLE = DISTORTION ADDED" };

struct Scene
{
    float s[4] {}, r = 0.0f;
    static float soft (const Frame& f, float m) { const int c = 20 + (int) (m * 460.0f); float v = 0.0f; for (int j = -16; j <= 16; ++j) v += f.outL[(size_t) (c + j)] * (1.0f - std::abs ((float) j) / 17.0f); return v / 10.0f; }
    void draw (Graphics& g, Rect a, const Frame& f, auto& p)
    {
        const int style = juce::jlimit (0, 3, (int) value (p, "style")); r = ease (r, f.level(), f.dt, 0.07f); const float add = ramp (p.meters().colourDb.load(), -60.0f, -10.0f); const char* names[] = { "SOFT", "HARD", "FOLD", "ASYM" };
        for (int k = 0; k < 4; ++k)
        {
            s[k] = ease (s[k], k == style ? 1.0f : 0.0f, f.dt, 0.15f); const Pt c (a.getX() + a.getWidth() * ((float) k + 0.5f) / 4.0f, a.getCentreY() + 5.0f); const float R = 13.0f + s[k] * (8.0f + a.getHeight() * 0.34f * r); const auto col = mix (scr::dim, hue (k), 0.35f + 0.65f * s[k]);
            auto skin = trace (180, [&] (int i) { const float u = (float) i / 180.0f, m = 1.0f - std::abs (2.0f * u - 1.0f), w = s[k] * (0.15f + 0.8f * add) * (soft (f, m) + 0.03f * std::sin (u * tau * 5.0f + (float) f.time * 4.0f)); return polar (c, R * (1.0f + juce::jlimit (-0.35f, 0.35f, w)), u * tau); }); skin.closeSubPath();
            g.setGradientFill (juce::ColourGradient (mix (col, scr::text, 0.55f), c.x - R * 0.4f, c.y - R * 0.5f, col, c.x + R * 0.5f, c.y + R * 0.8f, true)); g.fillPath (skin); g.setColour (juce::Colours::white.withAlpha (0.55f)); g.fillEllipse (Rect (R * 0.42f, R * 0.24f).withCentre (c.translated (-R * 0.36f, -R * 0.46f)));
            if (auto* q = dynamic_cast<juce::AudioParameterChoice*> (p.state.getParameter ("style"))) words (g, q->choices[k].toUpperCase(), Rect (90, 13).withCentre (c.translated (0, a.getHeight() * 0.44f - 1.0f)), 10.5f, k == style ? scr::text : scr::dim); else words (g, names[k], disc (c, R), 10.0f, scr::text);
        }
    }
};
} // namespace xazaui
