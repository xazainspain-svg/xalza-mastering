// XAZA skin kit (JUCE, header-only): gives every plug-in its own face while sharing one drawing code base.
// Each plug-in describes itself in GUI/Identity.h (colours, material, knob, panel, screen, emblem, typefaces) and
// includes this file afterwards. The palette is split in two sets because a light faceplate may carry a dark screen:
//   xazaui::text, panel, green ...        colours of the faceplate
//   xazaui::scr::text, panel, green ...   colours of displays; XAZA_SCREEN selects them inside a paint block
// "green" is the historical name of the accent / main trace, "greenDim" of the switched-on fill.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "XazaIdentityTypes.h"
#include "Identity.h"
#if XAZA_HAS_FONTS
 #include "XazaFontData.h"
#endif

namespace xazaui
{
using juce::Colour;

// ------------------------------------------------------------------------------------------------ colours
inline Colour mix (Colour a, Colour b, float t) { return a.interpolatedWith (b, t); }
inline float luma (Colour c) { return c.getPerceivedBrightness(); }
inline Colour inkOn (Colour c) { return luma (c) > 0.55f ? Colour (0xff14161a) : Colour (0xfff6f6f2); }

inline float relativeLuminance (Colour c)
{
    auto lin = [] (float v) { return v <= 0.04045f ? v / 12.92f : std::pow ((v + 0.055f) / 1.055f, 2.4f); };
    return 0.2126f * lin (c.getFloatRed()) + 0.7152f * lin (c.getFloatGreen()) + 0.0722f * lin (c.getFloatBlue());
}
inline float contrast (Colour a, Colour b) { const float x = relativeLuminance (a), y = relativeLuminance (b); return (juce::jmax (x, y) + 0.05f) / (juce::jmin (x, y) + 0.05f); }

/** Quieter version of an ink that keeps a contrast of 4.5:1 on its ground whenever the ink itself has it. */
inline Colour quiet (Colour ink, Colour ground, float amount)
{
    while (amount > 0.0f && contrast (mix (ink, ground, amount), ground) < 4.5f) amount -= 0.03f;
    return mix (ink, ground, juce::jmax (0.0f, amount));
}

const Colour face { identity.face }, faceAlt { identity.faceAlt }, panel { identity.panel }, text { identity.text }, green { identity.accent },
             panelEdge = mix (panel, text, 0.24f), dim = quiet (text, panel, 0.27f), greenDim = green, warn { identity.warn }, red { identity.alert },
             background = mix (panel, luma (panel) > 0.5f ? juce::Colours::white : juce::Colours::black, 0.30f);

/** c if it stands out on bg, otherwise plain black or white ink, whichever reads better. */
inline Colour legible (Colour c, Colour bg, float least = 3.0f)
{
    if (contrast (c, bg) >= least) return c;
    const Colour dark (0xff14161a), light (0xfff6f6f2);
    return contrast (dark, bg) > contrast (light, bg) ? dark : light;
}
const Colour faceInk = legible (text, face, 4.5f);   // small print written straight on the faceplate

/** A display colour used on a control group (band titles, band knobs): shifted towards the text colour until it reads. */
inline Colour onPanel (Colour c)
{
    const Colour base = c;
    for (float t = 0.0f; t < 0.95f && std::abs (luma (c) - luma (panel)) < 0.30f; t += 0.1f) c = mix (base, text, t);
    return c;
}

namespace scr
{
    const Colour background { identity.screen }, text { identity.screenText }, green { identity.trace },
                 panel = mix (background, text, 0.055f), panelEdge = mix (background, text, 0.17f), dim = quiet (text, background, 0.30f),
                 greenDim = mix (green, background, 0.5f), warn { identity.series[0] }, red { identity.screenAlert };
}

/** Secondary traces of the displays, always legible on the screen colour of the plug-in. */
const Colour serA { identity.series[0] }, serB { identity.series[1] }, serC { identity.series[2] }, serD { identity.series[3] },
             serE = mix (serB, scr::text, 0.45f), serF = mix (serC, serD, 0.5f), serG = mix (serA, scr::green, 0.5f), serDim = scr::dim;

#define XAZA_SCREEN using xazaui::scr::background; using xazaui::scr::text; using xazaui::scr::green; using xazaui::scr::panel; \
                    using xazaui::scr::panelEdge; using xazaui::scr::dim; using xazaui::scr::greenDim; using xazaui::scr::warn; using xazaui::scr::red; \
                    juce::ignoreUnused (background, text, green, panel, panelEdge, dim, greenDim, warn, red)

// ------------------------------------------------------------------------------------------------ typefaces
struct Typefaces
{
    juce::Typeface::Ptr title, regular, bold;
    Typefaces()
    {
       #if XAZA_HAS_FONTS
        title   = juce::Typeface::createSystemTypefaceFor (XazaFontData::title_ttf,   (size_t) XazaFontData::title_ttfSize);
        regular = juce::Typeface::createSystemTypefaceFor (XazaFontData::regular_ttf, (size_t) XazaFontData::regular_ttfSize);
        bold    = juce::Typeface::createSystemTypefaceFor (XazaFontData::bold_ttf,    (size_t) XazaFontData::bold_ttfSize);
       #endif
    }
};

inline juce::FontOptions uiFont (float height, int style = juce::Font::plain)
{
    juce::SharedResourcePointer<Typefaces> t;
    const auto& face_ = (style & juce::Font::bold) != 0 ? t->bold : t->regular;
    if (face_ == nullptr) return juce::FontOptions (height, style);
    return juce::FontOptions (face_).withHeight (height * identity.bodyScale);
}

inline juce::FontOptions titleFont (float height)
{
    juce::SharedResourcePointer<Typefaces> t;
    if (t->title == nullptr) return juce::FontOptions (height, juce::Font::bold);
    return juce::FontOptions (t->title).withHeight (height * identity.titleScale);
}

/** Caption whose *marked* words take the colours of the traces they name, in order. Uses the current font size; the rest is dim. */
inline void keyText (juce::Graphics& g, const juce::String& caption, juce::Rectangle<float> area, juce::Justification where, const std::vector<Colour>& colours)
{
    juce::AttributedString line; line.setJustification (where); line.setWordWrap (juce::AttributedString::none);
    const auto font = g.getCurrentFont();
    auto next = colours.begin(); bool marked = false;
    for (const auto& part : juce::StringArray::fromTokens (caption, "*", ""))
    {
        if (part.isNotEmpty()) line.append (part, font, marked && next != colours.end() ? *next++ : scr::dim);
        marked = ! marked;
    }
    line.draw (g, area);
}

// ------------------------------------------------------------------------------------------------ small shapes
inline juce::Rectangle<float> disc (juce::Point<float> c, float r) { return juce::Rectangle<float> (2 * r, 2 * r).withCentre (c); }

/** Volume of a plate that stands on the faceplate (high) or of a well cut in it (! high): soft shadow and lit edges, light from the top. */
inline void plateShadow (juce::Graphics& g, juce::Rectangle<float> r, float radius)
{
    for (int i = 4; i > 0; --i) { g.setColour (juce::Colours::black.withAlpha (0.075f)); g.fillRoundedRectangle (r.translated (0.0f, 2.0f).expanded ((float) i * 0.9f - 0.6f), radius + (float) i); }
}
inline void plateEdges (juce::Graphics& g, juce::Rectangle<float> r, float radius, bool high)
{
    const auto lit = juce::Colours::white.withAlpha (high ? 0.34f : 0.20f), dark = juce::Colours::black.withAlpha (high ? 0.34f : 0.42f);
    g.setGradientFill (juce::ColourGradient (high ? lit : dark, 0.0f, r.getY(), high ? dark : lit, 0.0f, r.getBottom(), false)); g.drawRoundedRectangle (r.reduced (0.7f), radius, 1.4f);
}

inline void drawEmblem (juce::Graphics& g, juce::Rectangle<float> area, Colour line, float weight = 1.7f)
{
    auto p = juce::Drawable::parseSVGPath (identity.emblem);   // drawn on a 24 x 24 grid
    const float s = juce::jmin (area.getWidth(), area.getHeight()) / 24.0f;
    p.applyTransform (juce::AffineTransform::scale (s).translated (area.getCentreX() - 12 * s, area.getCentreY() - 12 * s));
    g.setColour (line);
    g.strokePath (p, juce::PathStrokeType (weight * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

inline void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, float angle, Colour base)
{
    g.setGradientFill (juce::ColourGradient (base.brighter (0.5f), c.x - r, c.y - r, base.darker (0.5f), c.x + r, c.y + r, false));
    g.fillEllipse (disc (c, r));
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawLine ({ c.getPointOnCircumference (r * 0.7f, angle), c.getPointOnCircumference (r * 0.7f, angle + juce::MathConstants<float>::pi) }, 1.2f);
}

// ------------------------------------------------------------------------------------------------ faceplate
inline constexpr float headerHeight = 56.0f;

inline void drawMaterial (juce::Graphics& g, float w, float h)
{
    using namespace juce;
    Random rnd (identity.seed);
    const auto dark = Colours::black, light = Colours::white;
    const Rectangle<float> all (0, 0, w, h);
    g.setColour (face); g.fillRect (all);
    switch (identity.material)
    {
        case Material::Flat: break;
        case Material::Enamel:
            g.setGradientFill (ColourGradient (face.brighter (0.16f), 0, 0, face.darker (0.22f), 0, h, false)); g.fillRect (all);
            g.setGradientFill (ColourGradient (light.withAlpha (0.13f), 0, 0, light.withAlpha (0.0f), 0, headerHeight, false)); g.fillRect (0.0f, 0.0f, w, headerHeight);
            break;
        case Material::BrushedH:
            for (float y = 0; y < h; y += 1.0f) { g.setColour ((rnd.nextBool() ? light : dark).withAlpha (rnd.nextFloat() * 0.075f)); g.fillRect (0.0f, y, w, 1.0f); }
            g.setGradientFill (ColourGradient (light.withAlpha (0.14f), 0, 0, dark.withAlpha (0.14f), w, h, false)); g.fillRect (all);
            break;
        case Material::BrushedV:
            for (float x = 0; x < w; x += 1.0f) { g.setColour ((rnd.nextBool() ? light : dark).withAlpha (rnd.nextFloat() * 0.075f)); g.fillRect (x, 0.0f, 1.0f, h); }
            break;
        case Material::Hammered:
            for (int i = 0; i < 5200; ++i)
            {
                const float x = rnd.nextFloat() * w, y = rnd.nextFloat() * h, r = 2.0f + rnd.nextFloat() * 4.0f;
                g.setColour (dark.withAlpha (0.10f)); g.fillEllipse (x + 0.8f, y + 0.9f, r, r * 0.8f);
                g.setColour (face.brighter (0.05f + 0.16f * rnd.nextFloat())); g.fillEllipse (x, y, r, r * 0.8f);
            }
            break;
        case Material::Wood:
        {
            // grain on the header and the frame; the working area stays plain
            for (int i = 0; i < 260; ++i)
            {
                Path p; const float y0 = rnd.nextFloat() * h, a = 1.0f + rnd.nextFloat() * 5.0f, f = 0.004f + rnd.nextFloat() * 0.006f, ph = rnd.nextFloat() * 6.0f;
                p.startNewSubPath (0, y0);
                for (float x = 0; x <= w; x += 24.0f) p.lineTo (x, y0 + a * std::sin (x * f + ph));
                g.setColour ((rnd.nextInt (3) == 0 ? light : dark).withAlpha (0.05f + 0.09f * rnd.nextFloat())); g.strokePath (p, PathStrokeType (0.6f + 1.6f * rnd.nextFloat()));
            }
            g.setColour (faceAlt); g.fillRect (10.0f, headerHeight, w - 20.0f, h - headerHeight - 8.0f);
            break;
        }
        case Material::Grid:
            for (float x = 0; x < w; x += 10.0f) { g.setColour (text.withAlpha (std::fmod (x, 50.0f) < 1.0f ? 0.13f : 0.055f)); g.drawVerticalLine ((int) x, 0, h); }
            for (float y = 6; y < h; y += 10.0f) { g.setColour (text.withAlpha (std::fmod (y - 6, 50.0f) < 1.0f ? 0.13f : 0.055f)); g.drawHorizontalLine ((int) y, 0, w); }
            break;
        case Material::Stripes:   // racing stripes over the header, plain body
        {
            Path p; for (int k = 0; k < 2; ++k) p.addQuadrilateral (w * 0.50f + 46.0f * (float) k, 0, w * 0.50f + 30.0f + 46.0f * (float) k, 0, w * 0.50f + 46.0f * (float) k, headerHeight, w * 0.50f - 30.0f + 46.0f * (float) k, headerHeight);
            g.setColour (faceAlt); g.fillPath (p); g.fillRect (0.0f, h - 6.0f, w, 6.0f);
            break;
        }
        case Material::Bands:     // stacked colour bands under the header
        {
            const Colour cs[] = { faceAlt, mix (faceAlt, green, 0.5f), green };
            for (int k = 0; k < 3; ++k) { g.setColour (cs[k]); g.fillRect (0.0f, headerHeight - 9.0f + 3.0f * (float) k, w, 3.0f); }
            break;
        }
        case Material::SplitV:
            g.setColour (faceAlt); { const float x = w * (identity.layout == Layout::Mirrored ? 0.602f : 0.5f); g.fillRect (x, headerHeight, w - x, h); }
            break;
        case Material::SplitH:
            g.setColour (faceAlt); g.fillRect (0.0f, headerHeight, w, h - headerHeight);
            break;
        case Material::Aurora:
            for (int k = 0; k < 4; ++k)
            {
                const auto c = Point<float> (w * (0.12f + 0.27f * (float) k), h * (k % 2 == 0 ? 0.05f : 0.95f));
                const Colour col = k % 2 == 0 ? faceAlt : mix (faceAlt, green, 0.45f);
                g.setGradientFill (ColourGradient (col.withAlpha (0.75f), c.x, c.y, col.withAlpha (0.0f), c.x + w * 0.34f, c.y, true)); g.fillRect (all);
            }
            break;
        case Material::Gradient:
            g.setGradientFill (ColourGradient (face, 0, 0, faceAlt, w, h, false)); g.fillRect (all);
            break;
        case Material::Perforated:
            for (float y = 4; y < h; y += 7.0f)
                for (float x = 4 + (std::fmod (y, 14.0f) < 7.0f ? 3.5f : 0.0f); x < w; x += 7.0f) { g.setColour (dark.withAlpha (0.26f)); g.fillEllipse (x, y, 3.2f, 3.2f); }
            break;
        case Material::Weave:
            for (float y = 0; y < h; y += 5.0f)
                for (float x = 0; x < w; x += 5.0f) { g.setColour ((((int) (x / 5) + (int) (y / 5)) % 2 == 0 ? light : dark).withAlpha (0.045f + 0.03f * rnd.nextFloat())); g.fillRect (x, y, 5.0f, 5.0f); }
            break;
        case Material::Bricks:
            for (int row = 0; (float) row * 18.0f < h; ++row)
                for (float x = (row % 2) * -23.0f; x < w; x += 46.0f)
                { g.setColour (face.brighter (0.02f + 0.13f * rnd.nextFloat())); g.fillRect (x + 1.0f, (float) row * 18.0f + 1.0f, 44.0f, 16.0f); }
            break;
        case Material::Contours:
            for (int k = 1; k < 34; ++k)
            {
                Path p; const Point<float> c (w * 0.70f, h * 0.35f);
                for (int i = 0; i <= 90; ++i)
                {
                    const float a = MathConstants<float>::twoPi * (float) i / 90.0f, r = 24.0f * (float) k * (1.0f + 0.13f * std::sin (3 * a + 0.12f * (float) k) + 0.07f * std::sin (5 * a - 0.2f * (float) k));
                    const Point<float> q (c.x + r * std::cos (a), c.y + r * 0.72f * std::sin (a));
                    if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
                }
                g.setColour (text.withAlpha (k % 5 == 0 ? 0.16f : 0.075f)); g.strokePath (p, PathStrokeType (1.0f));
            }
            break;
        case Material::Rings:
            for (int k = 1; k < 46; ++k) { g.setColour (text.withAlpha (0.055f)); g.drawEllipse (disc ({ w * 0.5f, h * 1.02f }, 20.0f * (float) k), 1.0f); }
            break;
        case Material::Marble:
            for (int k = 0; k < 26; ++k)
            {
                Path p; float x = rnd.nextFloat() * w, y = -10.0f; p.startNewSubPath (x, y);
                while (y < h) { x += (rnd.nextFloat() - 0.35f) * 46.0f; y += 8.0f + rnd.nextFloat() * 26.0f; p.lineTo (x, y); }
                g.setColour (mix (face, text, 0.35f).withAlpha (0.10f + 0.16f * rnd.nextFloat())); g.strokePath (p.createPathWithRoundedCorners (18.0f), PathStrokeType (0.5f + 2.2f * rnd.nextFloat()));
            }
            break;
        case Material::Chequer:
            for (int row = 0; row < 2; ++row)
                for (int k = 0; (float) k * 7.0f < w; ++k) if ((k + row) % 2 == 0) { g.setColour (text); g.fillRect ((float) k * 7.0f, headerHeight - 14.0f + 7.0f * (float) row, 7.0f, 7.0f); }
            break;
        case Material::Hazard:
            for (float x = -20; x < w; x += 24.0f) { Path p; p.addQuadrilateral (x, h, x + 12, h, x + 20, h - 8, x + 8, h - 8); g.setColour (faceAlt); g.fillPath (p); }
            break;
        case Material::Rays:
            for (int k = 0; k < 40; k += 2)
            {
                const float a0 = MathConstants<float>::pi * (1.0f + (float) k / 40.0f), a1 = MathConstants<float>::pi * (1.0f + (float) (k + 1) / 40.0f), R = w * 1.3f;
                Path p; const Point<float> c (w * 0.5f, h * 1.05f); p.addTriangle (c, { c.x + R * std::cos (a0), c.y + R * std::sin (a0) }, { c.x + R * std::cos (a1), c.y + R * std::sin (a1) });
                g.setColour (faceAlt.withAlpha (0.55f)); g.fillPath (p);
            }
            break;
        case Material::Curtain:
            for (float x = 0; x < w; x += 34.0f)
            {
                ColourGradient cg (dark.withAlpha (0.34f), x, 0, dark.withAlpha (0.34f), x + 34.0f, 0, false); cg.addColour (0.45, light.withAlpha (0.10f));
                g.setGradientFill (cg); g.fillRect (x, 0.0f, 34.0f, h);
            }
            break;
    }
    g.setGradientFill (ColourGradient (light.withAlpha (0.10f), 0, 0, dark.withAlpha (0.16f), 0, h, false)); g.fillRect (all);   // light from the top, and the chamfer of the plate
    g.setColour (light.withAlpha (0.30f)); g.fillRect (0.0f, 0.0f, w, 1.6f); g.setColour (light.withAlpha (0.14f)); g.fillRect (0.0f, 0.0f, 1.6f, h);
    g.setColour (dark.withAlpha (0.34f)); g.fillRect (0.0f, h - 2.0f, w, 2.0f); g.setColour (dark.withAlpha (0.20f)); g.fillRect (w - 1.6f, 0.0f, 1.6f, h);
    if (identity.screws)
        for (int k = 0; k < 4; ++k) drawScrew (g, { k % 2 == 0 ? 8.0f : w - 8.0f, k < 2 ? 8.0f : h - 7.0f }, 4.2f, 0.7f + 0.9f * (float) k, mix (face, Colours::silver, 0.6f));
}

inline void drawHeader (juce::Graphics& g, float w, float titleWidth)
{
    using namespace juce;
    Colour ink = legible (text, face, 4.5f), brand = legible (green, face), mark = brand;
    const float H = headerHeight;
    switch (identity.header)
    {
        case Header::Plain: g.setColour (panelEdge); g.fillRect (0.0f, H - 1.0f, w, 1.0f); break;
        case Header::Bare: break;
        case Header::Block:       // emblem on a full-height colour block
            g.setColour (green); g.fillRect (0.0f, 0.0f, 52.0f, H); mark = inkOn (green); break;
        case Header::Bar:         // solid title bar
            g.setColour (identity.material == Material::Bands ? face : green); g.fillRect (0.0f, 0.0f, 58.0f + titleWidth + 24.0f, H - 10.0f);
            { Path p; const float x = 58.0f + titleWidth + 24.0f; p.addTriangle (x, 0, x + 20.0f, 0, x, H - 10.0f); g.fillPath (p); }
            ink = mark = inkOn (green); brand = ink.withAlpha (0.85f); break;
        case Header::Plate:       // engraved nameplate
        {
            const auto r = Rectangle<float> (12, 6, titleWidth + 62.0f, 44);
            g.setGradientFill (ColourGradient (green.brighter (0.35f), 0, 6, green.darker (0.25f), 0, 50, false)); g.fillRoundedRectangle (r, 3.0f);
            g.setColour (inkOn (green).withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (2.5f), 2.0f, 1.0f);
            ink = mark = inkOn (green); brand = ink.withAlpha (0.85f); break;
        }
        case Header::Badge:       // round badge behind the emblem
            g.setColour (green); g.fillEllipse (disc ({ 32, 28 }, 20.0f)); mark = inkOn (green); break;
        case Header::Ruled:
            g.setColour (text); g.fillRect (16.0f, 3.0f, w - 32.0f, 2.0f); g.setColour (text.withAlpha (0.5f)); g.fillRect (16.0f, H - 3.0f, w - 32.0f, 1.0f); break;
    }
    const auto cast = [] (Colour c) { return luma (c) > 0.5f ? Colours::black.withAlpha (0.45f) : Colours::white.withAlpha (0.40f); };   // relief: a dark letter is engraved, a light one stands out
    drawEmblem (g, { 16.0f, 13.4f, 32, 32 }, cast (mark)); drawEmblem (g, { 16, 12, 32, 32 }, mark);
    const bool chequer = identity.material == Material::Chequer;
    g.setFont (titleFont (25.0f));
    for (int k = 1; k >= 0; --k) { const Graphics::ScopedSaveState save (g); g.addTransform (AffineTransform::translation (0.0f, 1.3f * (float) k)); g.setColour (k == 1 ? cast (ink) : ink); g.drawFittedText (identity.title, Rectangle<float> (58, chequer ? 1.0f : 5.0f, titleWidth, 28).toNearestInt(), Justification::centredLeft, 1, 0.6f); }
    g.setColour (brand); g.setFont (uiFont (10.0f));
    g.drawFittedText ("XAZAINSPAIN AUDIO TECHNOLOGIES", Rectangle<float> (58, chequer ? 27.0f : 33.0f, titleWidth, 13).toNearestInt(), Justification::centredLeft, 1, 0.7f);
}

// ------------------------------------------------------------------------------------------------ panels and screens
/** Group of controls. The title, if any, is written in the 14 px line below the top edge (as every layout expects). */
inline void panelBox (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title = {}, int index = 0)
{
    using namespace juce;
    const float rad = identity.radius;
    Colour head = dim; const bool plate = identity.panelStyle != Panel::Open && identity.panelStyle != Panel::Brackets && identity.panelStyle != Panel::Recess;
    if (plate) plateShadow (g, r, rad);
    auto fill = [&] (Colour c) { g.setColour (c); g.fillRoundedRectangle (r, rad); };
    switch (identity.panelStyle)
    {
        case Panel::Fill: fill (panel); break;
        case Panel::Outline: fill (panel.withAlpha (0.55f)); g.setColour (mix (panel, text, 0.55f)); g.drawRoundedRectangle (r.reduced (0.6f), rad, 1.2f); head = text; break;
        case Panel::Brackets:
        {
            fill (panel.withAlpha (0.6f)); g.setColour (green); const float l = 12.0f, t = 1.8f;
            for (int k = 0; k < 4; ++k)
            {
                const float x = k % 2 == 0 ? r.getX() : r.getRight(), y = k < 2 ? r.getY() : r.getBottom(), dx = k % 2 == 0 ? 1.0f : -1.0f, dy = k < 2 ? 1.0f : -1.0f;
                g.fillRect (Rectangle<float> ({ x, y }, { x + dx * l, y + dy * t })); g.fillRect (Rectangle<float> ({ x, y }, { x + dx * t, y + dy * l }));
            }
            head = green; break;
        }
        case Panel::TopRule: fill (panel); g.setColour (index == 0 ? green : mix (green, text, 0.5f)); g.fillRect (r.withHeight (2.5f)); head = text; break;
        case Panel::Recess:
            fill (panel); g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.30f), 0, r.getY(), Colours::black.withAlpha (0.0f), 0, r.getY() + 9.0f, false)); g.fillRoundedRectangle (r, rad);
            g.setColour (Colours::white.withAlpha (0.16f)); g.drawLine (r.getX() + rad, r.getBottom(), r.getRight() - rad, r.getBottom(), 1.0f); break;
        case Panel::Raised:
            g.setColour (Colours::black.withAlpha (0.28f)); g.fillRoundedRectangle (r.translated (0.0f, 2.0f), rad);
            g.setGradientFill (ColourGradient (panel.brighter (0.10f), 0, r.getY(), panel.darker (0.06f), 0, r.getBottom(), false)); g.fillRoundedRectangle (r, rad);
            g.setColour (Colours::white.withAlpha (0.22f)); g.drawLine (r.getX() + rad, r.getY() + 0.5f, r.getRight() - rad, r.getY() + 0.5f, 1.0f); break;
        case Panel::Tab:
        {
            fill (panel);
            if (title.isNotEmpty())
            {
                const float tw = jmin (r.getWidth(), (float) GlyphArrangement::getStringWidthInt (Font (uiFont (11.0f, Font::bold)), title) + 18.0f);
                g.setColour (green); g.fillRoundedRectangle (r.withHeight (21.0f).withWidth (tw), jmin (rad, 8.0f)); head = inkOn (green);
            }
            break;
        }
        case Panel::Open:
            g.setColour (panelEdge); g.fillRect (r.getX() + 4, r.getY(), r.getWidth() - 8, 1.0f); g.setColour (green); g.fillRect (r.getX() + 4, r.getY() - 1.0f, 26.0f, 3.0f); head = text; break;
        case Panel::Double:
            fill (panel); g.setColour (mix (panel, green, 0.7f)); g.drawRoundedRectangle (r.reduced (1.0f), rad, 1.0f); g.drawRoundedRectangle (r.reduced (4.0f), jmax (0.0f, rad - 3.0f), 0.8f); head = green; break;
    }
    if (plate || identity.panelStyle == Panel::Recess) plateEdges (g, r, rad, plate);
    if (title.isNotEmpty())
    {
        g.setColour (head); g.setFont (uiFont (11.0f, Font::bold));
        g.drawFittedText (title, r.reduced (10, identity.panelStyle == Panel::Tab ? 3.5f : 6.0f).removeFromTop (14).toNearestInt(), Justification::centredLeft, 1, 0.7f);
    }
}
inline void panelBox (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title = {}, int index = 0) { panelBox (g, r.toFloat(), title, index); }

/** Bezel of a display. */
inline void screenBox (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float rad = identity.screenRadius;
    g.setColour (scr::panel); g.fillRoundedRectangle (r, rad);
    g.setColour (luma (face) > 0.5f && luma (scr::panel) < 0.4f ? juce::Colours::black.withAlpha (0.5f) : scr::panelEdge); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
    plateEdges (g, r, rad, false);
}
inline void screenBox (juce::Graphics& g, juce::Rectangle<int> r) { screenBox (g, r.toFloat()); }

/** Plot surface inside a display, with the texture of the tube / paper / LCD it imitates. */
inline void screenFill (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace juce;
    g.setColour (scr::background); g.fillRect (r);
    if (r.getWidth() < 60.0f || r.getHeight() < 40.0f) return;
    const auto ink = scr::text; const float deep = luma (scr::background) > 0.5f ? 0.16f : 0.34f;   // the glass lies below the bezel
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (deep), 0, r.getY(), Colours::transparentBlack, 0, r.getY() + 12.0f, false)); g.fillRect (r.withHeight (12.0f));
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (deep * 0.7f), r.getX(), 0, Colours::transparentBlack, r.getX() + 8.0f, 0, false)); g.fillRect (r.withWidth (8.0f));
    switch (identity.screenFx)
    {
        case Screen::Plain: break;
        case Screen::Scanlines: g.setColour (ink.withAlpha (0.035f)); for (float y = r.getY(); y < r.getBottom(); y += 3.0f) g.fillRect (r.getX(), y, r.getWidth(), 1.0f); break;
        case Screen::Glow:
        {
            const auto c = r.getCentre(); g.setGradientFill (ColourGradient (scr::green.withAlpha (0.15f), c.x, c.y, scr::green.withAlpha (0.0f), r.getX(), r.getY(), true)); g.fillRect (r); break;
        }
        case Screen::Paper: g.setColour (ink.withAlpha (0.06f)); for (float x = r.getX(); x < r.getRight(); x += 8.0f) g.fillRect (x, r.getY(), 1.0f, r.getHeight());
                            for (float y = r.getY(); y < r.getBottom(); y += 8.0f) g.fillRect (r.getX(), y, r.getWidth(), 1.0f); break;
        case Screen::Lcd: g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.16f), 0, r.getY(), Colours::white.withAlpha (0.06f), 0, r.getBottom(), false)); g.fillRect (r);
                          g.setColour (scr::background.darker (0.15f).withAlpha (0.35f)); for (float x = r.getX(); x < r.getRight(); x += 4.0f) g.fillRect (x, r.getY(), 0.7f, r.getHeight()); break;
        case Screen::Horizon: g.setGradientFill (ColourGradient (scr::green.withAlpha (0.0f), 0, r.getY(), scr::green.withAlpha (0.20f), 0, r.getBottom(), false)); g.fillRect (r); break;
    }
}
inline void screenFill (juce::Graphics& g, juce::Rectangle<int> r) { screenFill (g, r.toFloat()); }

/** Main trace of a display, in the hand of the plug-in. "base" is the level the Area style fills down to. */
inline void strokeTrace (juce::Graphics& g, const juce::Path& p, Colour c, float weight = 2.0f)
{
    using namespace juce;
    g.setColour (c);
    switch (identity.traceStyle)
    {
        case Trace::Line: g.strokePath (p, PathStrokeType (weight)); break;
        case Trace::Fine: g.strokePath (p, PathStrokeType (weight * 0.6f)); break;
        case Trace::Bold: g.strokePath (p, PathStrokeType (weight * 1.9f, PathStrokeType::curved, PathStrokeType::rounded)); break;
        case Trace::Glow:
            g.setColour (c.withAlpha (0.10f)); g.strokePath (p, PathStrokeType (weight * 5.5f)); g.setColour (c.withAlpha (0.22f)); g.strokePath (p, PathStrokeType (weight * 2.8f));
            g.setColour (mix (c, Colours::white, 0.35f)); g.strokePath (p, PathStrokeType (weight * 0.8f)); break;
        case Trace::Dots:
        {
            const float len = p.getLength(); for (float d = 0; d < len; d += 5.0f) g.fillEllipse (disc (p.getPointAlongPath (d), weight * 0.8f)); break;
        }
        case Trace::Dashed: { Path q; const float ds[] = { 7.0f, 3.5f }; PathStrokeType (weight).createDashedStroke (q, p, ds, 2); g.fillPath (q); break; }
        case Trace::Double: g.strokePath (p, PathStrokeType (weight * 0.6f), AffineTransform::translation (0, -1.7f)); g.strokePath (p, PathStrokeType (weight * 0.6f), AffineTransform::translation (0, 1.7f)); break;
    }
}

/** Gain-reduction instrument of the dynamics family. grDb <= 0, full scale fullDb (positive). */
inline void reductionMeter (juce::Graphics& g, juce::Rectangle<float> r, float grDb, float fullDb, const juce::String& caption)
{
    using namespace juce;
    const float x = jlimit (0.0f, 1.0f, -grDb / fullDb);
    const float marks[] = { 0.0f, 0.1f, 0.2f, 0.3f, 0.5f, 0.7f, 1.0f };
    auto captionAt = [&] (Rectangle<float> a, Colour c) { g.setColour (c); g.setFont (uiFont (10.0f)); g.drawFittedText (caption, a.toNearestInt(), Justification::centred, 1, 0.7f); };
    auto num = [&] (float m) { return String (roundToInt (-m * fullDb)); };
    switch (identity.meter)
    {
        case Meter::Dial: case Meter::Vu:
        {
            const bool vu = identity.meter == Meter::Vu;
            auto box = r.withSizeKeepingCentre (jmin (r.getWidth(), r.getHeight() * 1.75f), r.getHeight());
            Colour ink = vu ? Colour (0xff2a2118) : scr::text, hand = vu ? Colour (0xff1a1410) : scr::red;
            if (vu)
            {
                g.setColour (Colours::black.withAlpha (0.65f)); g.fillRoundedRectangle (box, 7.0f); box = box.reduced (5.0f);
                g.setGradientFill (ColourGradient (mix (Colour (identity.meterPlateArgb), Colours::white, 0.45f), box.getCentreX(), box.getBottom(), Colour (identity.meterPlateArgb), box.getX(), box.getY(), true)); g.fillRoundedRectangle (box, 4.0f);
            }
            else { screenBox (g, box); box = box.reduced (5.0f); }
            const Graphics::ScopedSaveState save (g); g.reduceClipRegion (box.toNearestInt());
            const Point<float> c (box.getCentreX(), box.getBottom() + box.getHeight() * 0.06f);
            const float rad = jmin (box.getWidth() * 0.56f, box.getHeight() * 0.80f), a1 = 0.84f, a0 = -a1;
            auto ang = [&] (float v) { return a1 - (a1 - a0) * v; };
            Path arc; arc.addCentredArc (c.x, c.y, rad, rad, 0, a0, a1, true); g.setColour (ink); g.strokePath (arc, PathStrokeType (vu ? 1.4f : 2.0f));
            Path hot; hot.addCentredArc (c.x, c.y, rad - 4, rad - 4, 0, a0, ang (0.5f), true); g.setColour (vu ? Colour (0xffb5281c) : scr::green); g.strokePath (hot, PathStrokeType (3.0f));
            for (float m : marks)
            {
                g.setColour (ink); g.drawLine ({ c.getPointOnCircumference (rad - 7, ang (m)), c.getPointOnCircumference (rad + 4, ang (m)) }, 1.3f);
                g.setFont (uiFont (11.0f, Font::bold)); g.drawText (num (m), Rectangle<float> (30, 13).withCentre (c.getPointOnCircumference (rad + 13, ang (m))), Justification::centred);
            }
            captionAt (box.withTrimmedTop (box.getHeight() * 0.62f).withHeight (14), ink.withAlpha (0.8f));
            g.setColour (Colours::black.withAlpha (0.18f)); g.drawLine ({ c.translated (3, 3), c.getPointOnCircumference (rad + 2, ang (x)).translated (3, 3) }, 2.0f);
            g.setColour (hand); g.drawLine ({ c, c.getPointOnCircumference (rad + 2, ang (x)) }, vu ? 1.8f : 2.4f); g.fillEllipse (disc (c, 12.0f));
            break;
        }
        case Meter::Ladder:
        {
            screenBox (g, r); auto a = r.reduced (16.0f, 12.0f); captionAt (a.removeFromBottom (16), scr::dim); auto lab = a.removeFromBottom (16);
            const int n = 36; const float w = a.getWidth() / (float) n;
            for (int i = 0; i < n; ++i)
            {
                const float v = ((float) i + 0.5f) / (float) n; const Colour on = v < 0.35f ? scr::green : (v < 0.7f ? serA : scr::red);
                g.setColour (v <= x ? on : on.withAlpha (0.13f)); g.fillRoundedRectangle (a.getX() + w * (float) i + 1.0f, a.getY(), w - 2.5f, a.getHeight(), 1.5f);
            }
            g.setColour (scr::dim); g.setFont (uiFont (11.0f)); for (float m : marks) g.drawText (num (m), Rectangle<float> (30, 14).withCentre ({ a.getX() + m * a.getWidth(), lab.getCentreY() }), Justification::centred);
            break;
        }
        case Meter::Tower:
        {
            screenBox (g, r); auto a = r.reduced (16.0f, 12.0f); captionAt (a.removeFromBottom (16), scr::dim);
            const int rows = 14, cols = 9; const float cw = a.getWidth() / (float) cols, ch = a.getHeight() / (float) rows;
            for (int k = 0; k < cols; ++k)   // taller to the centre, hanging from the top
            {
                const float shape = 1.0f - 0.55f * std::abs ((float) k - 4.0f) / 4.0f;
                for (int i = 0; i < rows; ++i)
                {
                    const float v = ((float) i + 0.5f) / (float) rows; const Colour on = mix (scr::green, scr::red, v);
                    g.setColour (v <= x * shape ? on : on.withAlpha (0.10f)); g.fillRect (a.getX() + cw * (float) k + 2.0f, a.getY() + ch * (float) i + 1.5f, cw - 4.0f, ch - 3.0f);
                }
            }
            g.setColour (scr::dim); g.setFont (uiFont (10.0f)); for (float m : { 0.0f, 0.5f, 1.0f }) g.drawText (num (m), Rectangle<float> (a.getX() + cw * 4.0f, a.getY() + jmin (m * a.getHeight(), a.getHeight() - 12.0f), cw, 12), Justification::centred);
            break;
        }
        case Meter::Digits:
        {
            screenBox (g, r); auto a = r.reduced (16.0f, 10.0f); captionAt (a.removeFromBottom (16), scr::dim); auto bar = a.removeFromBottom (10); a.removeFromBottom (6);
            g.setColour (scr::green); g.setFont (titleFont (jmin (76.0f, a.getHeight() * 0.8f) / jmax (1.0f, identity.titleScale))); g.drawFittedText (String (grDb, 1), a.toNearestInt(), Justification::centred, 1, 0.5f);
            g.setColour (scr::panelEdge); g.fillRoundedRectangle (bar, 5.0f); g.setColour (scr::red); g.fillRoundedRectangle (bar.withWidth (jmax (10.0f, bar.getWidth() * x)), 5.0f);
            break;
        }
        case Meter::Bubble:       // spirit level: the bubble leaves the centre marks as the gain moves
        {
            screenBox (g, r); auto a = r.reduced (18.0f, 14.0f); captionAt (a.removeFromBottom (16), scr::dim);
            auto tube = a.withSizeKeepingCentre (a.getWidth(), jmin (a.getHeight() * 0.62f, 74.0f)); const float tr = tube.getHeight() * 0.5f;
            g.setGradientFill (ColourGradient (scr::green.darker (0.25f), 0, tube.getY(), scr::green.brighter (0.35f), 0, tube.getBottom(), false)); g.fillRoundedRectangle (tube, tr);
            g.setColour (Colours::white.withAlpha (0.35f)); g.fillRoundedRectangle (tube.reduced (tr * 0.7f, 6.0f).withHeight (5.0f), 2.5f);
            const float bx = tube.getRight() - tr * 1.9f - x * (tube.getWidth() - tr * 3.6f);
            g.setColour (Colours::black.withAlpha (0.65f));
            for (float m : marks) { const float mx = tube.getRight() - tr * 1.9f - m * (tube.getWidth() - tr * 3.6f); g.fillRect (mx - 0.75f, tube.getY(), 1.5f, tube.getHeight()); g.setFont (uiFont (11.0f, Font::bold)); }
            g.setGradientFill (ColourGradient (Colours::white, bx - 8, tube.getY() + 8, mix (scr::green, Colours::white, 0.55f), bx + 16, tube.getBottom() - 6, false)); g.fillEllipse (Rectangle<float> (tr * 1.9f, tube.getHeight() * 0.70f).withCentre ({ bx, tube.getCentreY() }));
            g.setColour (scr::text); for (float m : marks) g.drawText (num (m), Rectangle<float> (30, 14).withCentre ({ tube.getRight() - tr * 1.9f - m * (tube.getWidth() - tr * 3.6f), tube.getBottom() + 10.0f }), Justification::centred);
            break;
        }
        case Meter::Iris:         // ring closing with the reduction
        {
            screenBox (g, r); auto a = r.reduced (10.0f); captionAt (a.removeFromBottom (14), scr::dim); const auto c = a.getCentre(); const float R = jmin (a.getWidth(), a.getHeight()) * 0.5f;
            const int n = 48;
            for (int i = 0; i < n; ++i)
            {
                const float v = ((float) i + 0.5f) / (float) n, an = MathConstants<float>::twoPi * v; const bool on = v <= x; const Colour col = mix (scr::green, scr::red, v);
                g.setColour (on ? col : col.withAlpha (0.15f)); g.drawLine ({ c.getPointOnCircumference (R * 0.74f, an), c.getPointOnCircumference (R, an) }, 3.2f);
            }
            g.setColour (scr::text); g.setFont (uiFont (R * 0.44f, Font::bold)); g.drawText (String (grDb, 1), disc (c, R * 0.7f), Justification::centred);
            break;
        }
    }
}

// ------------------------------------------------------------------------------------------------ solid controls
/** Set by XazaSolid.h, which every plug-in with a 3D scene includes: controls rendered as solids. Without it the skin draws them flat.
    "store" keeps the pictures already rendered, one store per window. */
struct SolidKnob { juce::Rectangle<float> full; float pos, start, end; Colour on; float alpha; };
struct SolidKey { juce::Rectangle<float> area; float radius; bool on, hot, down; Colour lit; float alpha; };
inline void (*solidKnob) (juce::Graphics&, std::shared_ptr<void>& store, const SolidKnob&) = nullptr;
inline void (*solidKey) (juce::Graphics&, std::shared_ptr<void>& store, const SolidKey&) = nullptr;

// ------------------------------------------------------------------------------------------------ layout
/** Rearranges the finished layout inside "body": mirrored in x and / or y. What belongs together moves as one unit, so knob rows
    and band columns keep their reading order while the plug-in gets its own composition. A unit is a top-level block with all it
    contains, a row of blocks of the same height, or a cluster of controls that stand directly on the faceplate. */
inline void arrange (juce::Component& content, juce::Rectangle<int> body, const std::vector<juce::Rectangle<int>*>& areas)
{
    using Rect = juce::Rectangle<int>;
    const bool mx = identity.layout == Layout::Mirrored || identity.layout == Layout::Turned, my = identity.layout == Layout::Flipped || identity.layout == Layout::Turned;
    for (auto* c : content.getChildren())                         // captions printed on the bare faceplate
        if (auto* l = dynamic_cast<juce::Label*> (c))
        {
            bool boxed = false; for (auto* b : areas) boxed = boxed || b->contains (l->getBounds().getCentre());
            if (! boxed) l->setColour (juce::Label::textColourId, faceInk);
        }
    if (! mx && ! my) return;
    std::vector<Rect> blocks, loose;
    auto inside = [] (const std::vector<Rect>& list, Rect r) { for (const auto& b : list) if (b.contains (r.getCentre())) return true; return false; };
    for (auto* a : areas)
    {
        bool top = ! a->isEmpty();
        for (auto* b : areas) if (a != b && b->contains (a->getCentre()) && b->getWidth() * b->getHeight() > a->getWidth() * a->getHeight()) top = false;
        if (top) blocks.push_back (*a);
    }
    for (auto* c : content.getChildren())
        if (! c->getBounds().isEmpty() && c->getBounds().getCentreY() >= body.getY() - 8 && ! inside (blocks, c->getBounds())) loose.push_back (c->getBounds());
    auto fuse = [] (std::vector<Rect>& list, auto&& together)
    {
        for (size_t i = 0; i < list.size(); ++i)
            for (size_t k = i + 1; k < list.size(); ++k)
                if (together (list[i], list[k])) { list[i] = list[i].getUnion (list[k]); list.erase (list.begin() + (long) k); i = 0; k = 0; }
    };
    // blocks standing side by side at the same height are one row: main controls first, output last
    auto same = [] (int a, int b) { return std::abs (a - b) <= 2; };
    fuse (blocks, [&] (Rect a, Rect b) { return same (a.getY(), b.getY()) && same (a.getHeight(), b.getHeight()) && a.expanded (24, 0).intersects (b); });
    fuse (loose, [&] (Rect a, Rect b)
    {
        if (! a.expanded (60, 40).intersects (b)) return false;
        const auto both = a.getUnion (b).reduced (6);
        for (const auto& k : blocks) if (k.intersects (both)) return false;
        return true;
    });
    blocks.insert (blocks.end(), loose.begin(), loose.end());
    auto travel = [&] (Rect r)
    {
        for (const auto& b : blocks)
            if (b.contains (r.getCentre()))
                return r.translated (mx ? body.getX() + body.getRight() - b.getRight() - b.getX() : 0, my ? body.getY() + body.getBottom() - b.getBottom() - b.getY() : 0);
        return r;
    };
    for (auto* c : content.getChildren())
        if (! c->getBounds().isEmpty() && c->getBounds().getCentreY() >= body.getY() - 8) c->setBounds (travel (c->getBounds()));   // the header row stays
    for (auto* a : areas) *a = travel (*a);
}

// ------------------------------------------------------------------------------------------------ controls
class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        using namespace juce;
        const bool light = luma (panel) > 0.5f;
        const Colour field = identity.readout == Readout::Screen ? scr::background : (identity.readout == Readout::Bare ? Colours::transparentBlack : background);
        setColour (Slider::textBoxTextColourId, identity.readout == Readout::Screen ? scr::green : text);
        setColour (Slider::textBoxOutlineColourId, identity.readout == Readout::Boxed ? panelEdge : Colours::transparentBlack);
        setColour (Slider::textBoxBackgroundColourId, field);
        setColour (Slider::textBoxHighlightColourId, green.withAlpha (0.45f));
        setColour (Slider::thumbColourId, green); setColour (Slider::trackColourId, green); setColour (Slider::backgroundColourId, panelEdge);
        setColour (TextEditor::backgroundColourId, background); setColour (TextEditor::textColourId, text);
        setColour (TextEditor::outlineColourId, panelEdge); setColour (TextEditor::focusedOutlineColourId, green);
        setColour (Label::textColourId, dim);
        setColour (ComboBox::backgroundColourId, panel); setColour (ComboBox::textColourId, text); setColour (ComboBox::outlineColourId, panelEdge); setColour (ComboBox::arrowColourId, green);
        const Colour menu = panel.withAlpha (1.0f);
        setColour (PopupMenu::backgroundColourId, menu); setColour (PopupMenu::textColourId, text);
        setColour (PopupMenu::highlightedBackgroundColourId, green); setColour (PopupMenu::highlightedTextColourId, inkOn (green));
        setColour (ToggleButton::textColourId, text);
        setColour (TextButton::buttonColourId, panel); setColour (TextButton::buttonOnColourId, green); setColour (TextButton::textColourOffId, text); setColour (TextButton::textColourOnId, inkOn (green));
        setColour (TooltipWindow::backgroundColourId, light ? Colour (0xff202226) : Colour (0xfff2f2ee)); setColour (TooltipWindow::textColourId, light ? Colours::white : Colour (0xff1a1c20));
        setColour (TooltipWindow::outlineColourId, green);
    }

    /** Faceplate and header, rendered once per size. Call with the design transform already applied.
        freeUntil: x of the first small print in the header; header controls are found in "content". */
    void paintFace (juce::Graphics& g, const juce::Component& content, int w, int h, int freeUntil = 100000)
    {
        const float s = juce::jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        const int iw = juce::roundToInt ((float) w * s), ih = juce::roundToInt ((float) h * s);
        if (cache.getWidth() != iw || cache.getHeight() != ih)
        {
            cache = juce::Image (juce::Image::RGB, iw, ih, true);
            for (auto* c : content.getChildren()) if (c->isVisible() && ! c->getBounds().isEmpty() && c->getBounds().getCentreY() < (int) headerHeight) freeUntil = juce::jmin (freeUntil, c->getX());
            const float name = juce::GlyphArrangement::getStringWidth (juce::Font (titleFont (25.0f)), identity.title) + 6.0f;
            const float titleWidth = juce::jmin ((float) freeUntil - 74.0f, juce::jmax (170.0f, name));
            juce::Graphics ig (cache); ig.addTransform (juce::AffineTransform::scale (s));
            drawMaterial (ig, (float) w, (float) h);
            drawHeader (ig, (float) w, titleWidth);
        }
        g.drawImage (cache, juce::Rectangle<float> (0, 0, (float) w, (float) h));
    }

    juce::Font getComboBoxFont (juce::ComboBox& b) override { return juce::Font (uiFont (juce::jmin (15.0f, (float) b.getHeight() * 0.62f))); }
    juce::Font getPopupMenuFont() override { return juce::Font (uiFont (15.0f)); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return juce::Font (uiFont (juce::jmin (12.5f, (float) h * 0.6f), juce::Font::bold)); }
    juce::Font getLabelFont (juce::Label& l) override
    {
        const auto f = l.getFont();
        return f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName() ? juce::Font (uiFont (f.getHeight(), f.getStyleFlags())) : f;
    }
    juce::Label* createSliderTextBox (juce::Slider& s) override { auto* l = LookAndFeel_V4::createSliderTextBox (s); l->setFont (juce::Font (uiFont (13.0f))); l->setMinimumHorizontalScale (0.65f); return l; }

    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hot, bool down) override
    {
        key (g, b.getLocalBounds().toFloat().reduced (2.0f), b.getButtonText(), b.getToggleState(), hot, down, b.isEnabled(), green, {});
    }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const Colour&, bool hot, bool down) override
    {
        const bool on = b.getToggleState();
        key (g, b.getLocalBounds().toFloat().reduced (1.0f), b.getButtonText(), on, hot, down, b.isEnabled(), on ? b.findColour (juce::TextButton::buttonOnColourId) : green,
             on ? Colour() : b.findColour (juce::TextButton::textColourOffId));
    }
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override {}   // written by key()

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        using namespace juce;
        auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
        const float a = box.isEnabled() ? 1.0f : 0.45f;
        const float rad = keyRadius (r);
        g.setColour ((identity.button == Button::Solid ? mix (panel, text, 0.13f) : panel).withAlpha (a));
        if (identity.button != Button::Underline || box.getY() < (int) headerHeight) g.fillRoundedRectangle (r, rad);
        g.setColour ((identity.button == Button::Underline ? green : mix (panel, text, 0.42f)).withAlpha (a));
        if (identity.button == Button::Underline) g.fillRect (r.removeFromBottom (1.6f)); else g.drawRoundedRectangle (r, rad, 1.0f);
        const Point<float> c ((float) w - 12.0f, (float) h * 0.5f);
        g.setColour (green.withAlpha (a));
        Path p;
        switch (identity.button)
        {
            case Button::Solid: case Button::Push: p.addTriangle (c.x - 4, c.y - 2, c.x + 4, c.y - 2, c.x, c.y + 3); g.fillPath (p); break;
            case Button::Pill: g.fillEllipse (disc (c, 3.5f)); break;
            case Button::Lamp: p.addTriangle (c.x - 4, c.y - 1.5f, c.x + 4, c.y - 1.5f, c.x, c.y - 5.5f); p.addTriangle (c.x - 4, c.y + 1.5f, c.x + 4, c.y + 1.5f, c.x, c.y + 5.5f); g.fillPath (p); break;
            case Button::Underline: case Button::Frame: p.startNewSubPath (c.x - 4, c.y - 2); p.lineTo (c.x, c.y + 2); p.lineTo (c.x + 4, c.y - 2); g.strokePath (p, PathStrokeType (1.6f)); break;
        }
    }

private:
    static float keyRadius (juce::Rectangle<float> r) { return identity.button == Button::Pill ? r.getHeight() * 0.5f : juce::jmin (identity.radius, 6.0f); }

    void key (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name, bool on, bool hot, bool down, bool enabled, Colour lit, Colour offText)
    {
        using namespace juce;
        const Graphics::ScopedSaveState save (g); if (! enabled) g.setOpacity (0.5f);
        const float al = enabled ? 1.0f : 0.45f, rad = keyRadius (r);
        Colour ink = on ? inkOn (lit) : (offText.isTransparent() ? (hot ? text : dim) : offText);
        const Colour rim = hot ? mix (panel, text, 0.6f) : mix (panel, text, 0.36f);
        if (solidKey != nullptr && r.getHeight() >= 12.0f)
        {
            solidKey (g, solids, { r, rad, on, hot, down, lit, al }); r = r.withTrimmedBottom (3.0f).translated (0.0f, down || on ? 1.0f : 0.0f);
            if (! on) ink = legible (offText.isTransparent() ? text : offText, mix (panel, text, 0.16f), 4.5f);
            if (identity.button == Button::Lamp || identity.button == Button::Underline) { ink = on ? text : ink; r = r.withTrimmedBottom (r.getHeight() > 18.0f ? 4.0f : 1.5f); }
        }
        else switch (identity.button)
        {
            case Button::Solid: g.setColour ((on ? lit : mix (panel, text, hot ? 0.20f : 0.12f)).withMultipliedAlpha (al)); g.fillRoundedRectangle (r, rad); break;
            case Button::Pill: case Button::Frame:
                g.setColour ((on ? lit : panel).withMultipliedAlpha (al)); g.fillRoundedRectangle (r, rad); g.setColour ((on ? lit : rim).withMultipliedAlpha (al)); g.drawRoundedRectangle (r, rad, 1.1f); break;
            case Button::Push:
            {
                if (! down) { g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0, 1.5f), rad); }
                const Colour b = on ? lit : mix (panel, text, 0.14f); g.setGradientFill (ColourGradient (b.brighter (0.22f).withMultipliedAlpha (al), 0, r.getY(), b.darker (0.18f).withMultipliedAlpha (al), 0, r.getBottom(), false));
                g.fillRoundedRectangle (r, rad); break;
            }
            case Button::Lamp:
            {
                g.setColour (mix (panel, text, 0.08f).withMultipliedAlpha (al)); g.fillRoundedRectangle (r, rad); g.setColour (rim.withMultipliedAlpha (al)); g.drawRoundedRectangle (r, rad, 1.0f);
                const auto bar = Rectangle<float> (jmin (18.0f, r.getWidth() * 0.5f), 3.0f).withCentre ({ r.getCentreX(), r.getBottom() - 4.0f });
                if (on) { g.setColour (lit.withAlpha (0.28f)); g.fillRoundedRectangle (bar.expanded (3.0f), 4.0f); }
                g.setColour ((on ? lit : mix (panel, text, 0.25f)).withMultipliedAlpha (al)); g.fillRoundedRectangle (bar, 1.5f); ink = on ? text : ink; r = r.withTrimmedBottom (4.0f); break;
            }
            case Button::Underline:
                g.setColour ((on ? lit : rim).withMultipliedAlpha (al)); g.fillRect (r.withTop (r.getBottom() - (on ? 3.0f : 1.0f))); ink = on ? text : ink; break;
        }
        g.setColour (ink.withMultipliedAlpha (al)); g.setFont (uiFont (jmin (12.5f, r.getHeight() * 0.6f), Font::bold));
        g.drawFittedText (name, r.reduced (3, 0).toNearestInt(), Justification::centred, name.length() > 12 && r.getHeight() > 26 ? 2 : 1, 0.65f);
    }

    juce::Image cache; std::shared_ptr<void> solids;
};

inline void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    using namespace juce;
    const float al = s.isEnabled() ? 1.0f : 0.35f;
    const auto full = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const auto bounds = full.reduced (5.0f);
    const float r = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f, a = start + pos * (end - start);
    if (solidKnob != nullptr && r > 6.0f) { solidKnob (g, solids, { full, pos, start, end, (s.isColourSpecified (Slider::rotarySliderFillColourId) ? s.findColour (Slider::rotarySliderFillColourId) : green), al }); return; }
    const auto c = bounds.getCentre();
    const auto on = (s.isColourSpecified (Slider::rotarySliderFillColourId) ? s.findColour (Slider::rotarySliderFillColourId) : green).withMultipliedAlpha (al);
    const Colour body = Colour (identity.knobBody).withMultipliedAlpha (al), mark = Colour (identity.knobMark).withMultipliedAlpha (al), rail = mix (panel, text, 0.22f).withMultipliedAlpha (al), ink = text.withMultipliedAlpha (al);
    auto arc = [&] (float rad, float from, float to, float t, Colour col, bool round = true)
    { Path p; p.addCentredArc (c.x, c.y, rad, rad, 0, from, to, true); g.setColour (col); g.strokePath (p, PathStrokeType (t, PathStrokeType::curved, round ? PathStrokeType::rounded : PathStrokeType::butt)); };
    auto at = [&] (float rad, float an) { return c.getPointOnCircumference (rad, an); };
    auto ticks = [&] (int n, float r0, float r1, float t, Colour col) { for (int i = 0; i <= n; ++i) { const float an = start + (end - start) * (float) i / (float) n; g.setColour (col); g.drawLine ({ at (r0, an), at (r1, an) }, t); } };
    auto shadow = [&] (float rad) { g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.42f * al), c.x, c.y + rad * 0.16f, Colours::transparentBlack, c.x, c.y + rad * 1.28f, true)); g.fillEllipse (disc (c.translated (0, rad * 0.14f), rad * 1.14f)); };
    auto dome = [&] (float rad, Colour col, float depth = 0.35f) { g.setGradientFill (ColourGradient (col.brighter (depth), c.x - rad * 0.5f, c.y - rad * 0.8f, col.darker (depth), c.x + rad * 0.5f, c.y + rad * 0.9f, false)); g.fillEllipse (disc (c, rad)); };
    auto turn = [&] (Path p, Colour col) { p.applyTransform (AffineTransform::rotation (a).translated (c)); g.setColour (col); g.fillPath (p); };

    switch (identity.knob)
    {
        case Knob::Arc:
            arc (r - 3, start, end, 4, rail); arc (r - 3, start, a, 4, on); g.setColour (body); g.fillEllipse (disc (c, r * 0.65f)); g.setColour (mark); g.drawLine ({ at (r * 0.25f, a), at (r * 0.6f, a) }, 2.0f); break;
        case Knob::Skirted:
            ticks (10, r * 0.90f, r, 1.4f, ink.withMultipliedAlpha (0.8f)); shadow (r * 0.80f); dome (r * 0.82f, body.darker (0.25f), 0.2f); dome (r * 0.55f, body, 0.4f);
            g.setColour (mark); g.drawLine ({ at (r * 0.10f, a), at (r * 0.80f, a) }, 2.6f); break;
        case Knob::Machined:
        {
            arc (r - 1.5f, start, end, 1.5f, rail); arc (r - 1.5f, start, a, 3.0f, on, false); shadow (r * 0.80f); g.setColour (body.darker (0.6f)); g.fillEllipse (disc (c, r * 0.82f));
            for (int i = 0; i < 48; ++i) { const float an = MathConstants<float>::twoPi * (float) i / 48.0f; Path p; p.addPieSegment (disc (c, r * 0.78f), an, an + 0.14f, 0); g.setColour (body.brighter (0.28f + 0.28f * std::cos (2.0f * an + 0.8f)).withMultipliedAlpha (0.96f)); g.fillPath (p); }
            g.setColour (body.darker (0.25f)); g.drawEllipse (disc (c, r * 0.60f), 1.0f); g.setColour (mark); g.drawLine ({ at (r * 0.42f, a), at (r * 0.76f, a) }, 3.0f); break;
        }
        case Knob::ChickenHead:
        {
            ticks (10, r * 0.88f, r, 1.6f, ink); shadow (r * 0.62f); Path p; p.startNewSubPath (0, -r * 0.88f); p.cubicTo (r * 0.16f, -r * 0.5f, r * 0.46f, -r * 0.25f, r * 0.46f, r * 0.10f); p.cubicTo (r * 0.46f, r * 0.66f, -r * 0.46f, r * 0.66f, -r * 0.46f, r * 0.10f); p.cubicTo (-r * 0.46f, -r * 0.25f, -r * 0.16f, -r * 0.5f, 0, -r * 0.88f); p.closeSubPath();
            turn (p, body); Path ridge; ridge.addRoundedRectangle (-r * 0.09f, -r * 0.80f, r * 0.18f, r * 1.2f, r * 0.08f); turn (ridge, body.brighter (0.35f)); Path l; l.addRectangle (-1.2f, -r * 0.82f, 2.4f, r * 0.42f); turn (l, mark); break;
        }
        case Knob::LedRing:
            for (int i = 0; i < 17; ++i) { const float v = (float) i / 16.0f, an = start + (end - start) * v; const bool lit = v <= pos + 0.02f; if (lit) { g.setColour (on.withMultipliedAlpha (0.25f)); g.fillEllipse (disc (at (r * 0.90f, an), r * 0.115f + 1.0f)); } g.setColour (lit ? on : rail); g.fillEllipse (disc (at (r * 0.90f, an), r * 0.065f + 0.5f)); }
            shadow (r * 0.6f); dome (r * 0.66f, body); g.setColour (mark); g.fillEllipse (disc (at (r * 0.46f, a), r * 0.07f + 0.8f)); break;
        case Knob::Pie:
        {
            g.setColour (rail); g.fillEllipse (disc (c, r * 0.96f)); Path p; p.addPieSegment (disc (c, r * 0.96f), start, a, 0); g.setColour (on); g.fillPath (p); g.setColour (body); g.fillEllipse (disc (c, r * 0.52f)); g.setColour (mark); g.fillEllipse (disc (at (r * 0.34f, a), r * 0.08f + 0.6f)); break;
        }
        case Knob::Fluted:
        {
            ticks (10, r * 0.91f, r, 1.2f, ink.withMultipliedAlpha (0.7f)); shadow (r * 0.8f); Path p; for (int i = 0; i <= 120; ++i) { const float an = MathConstants<float>::twoPi * (float) i / 120.0f, q = r * (0.80f + 0.045f * std::cos (12.0f * an)); const Point<float> pt (q * std::sin (an), -q * std::cos (an)); if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt); }
            turn (p, body); dome (r * 0.56f, body.brighter (0.1f), 0.28f); g.setColour (mark); g.drawLine ({ at (r * 0.30f, a), at (r * 0.82f, a) }, 3.0f); break;
        }
        case Knob::Drafted:
            ticks (20, r * 0.88f, r * 0.96f, 0.8f, ink.withMultipliedAlpha (0.6f)); ticks (4, r * 0.80f, r * 0.96f, 1.2f, ink); g.setColour (ink); g.drawEllipse (disc (c, r * 0.70f), 1.2f); g.drawEllipse (disc (c, 2.0f), 1.0f); g.setColour (on); g.drawLine ({ c, at (r * 0.92f, a) }, 2.0f); break;
        case Knob::Capped:
            arc (r - 1.5f, start, end, 1.0f, ink.withMultipliedAlpha (0.5f), false); g.setColour (on); g.fillEllipse (disc (at (r - 1.5f, a), 2.6f)); shadow (r * 0.76f); dome (r * 0.80f, body, 0.16f); dome (r * 0.42f, Colour (identity.accent).withMultipliedAlpha (al), 0.45f); g.setColour (mark); g.drawLine ({ at (r * 0.48f, a), at (r * 0.76f, a) }, 2.6f); break;
        case Knob::Segments:
        {
            const int n = 15; const float st = (end - start) / (float) n; for (int i = 0; i < n; ++i) arc (r * 0.86f, start + st * (float) i + 0.045f, start + st * (float) (i + 1) - 0.045f, r * 0.24f, (float) i + 0.5f <= pos * (float) n ? on : rail, false);
            g.setColour (body); g.fillEllipse (disc (c, r * 0.60f)); g.setColour (mark); g.drawLine ({ at (r * 0.34f, a), at (r * 0.58f, a) }, 2.8f); break;
        }
        case Knob::GlassDome:
            arc (r - 2, start, end, 2.0f, rail); shadow (r * 0.78f); g.setColour (body.darker (0.5f)); g.fillEllipse (disc (c, r * 0.82f));
            g.setGradientFill (ColourGradient (mix (on, Colours::white, 0.35f * pos).withMultipliedAlpha (0.35f + 0.65f * pos), c.x, c.y + r * 0.2f, body, c.x, c.y - r * 0.78f, true)); g.fillEllipse (disc (c, r * 0.76f));
            g.setColour (Colours::white.withAlpha (0.30f * al)); g.fillEllipse (Rectangle<float> (r * 0.75f, r * 0.34f).withCentre (c.translated (0, -r * 0.46f))); g.setColour (mark); g.fillEllipse (disc (at (r - 2, a), 3.2f)); break;
        case Knob::Square:
        {
            arc (r * 0.95f, start, end, 1.4f, rail); arc (r * 0.95f, start, a, 3.0f, on, false); Path p; const float q = r * 0.60f; p.addRoundedRectangle (-q, -q, 2 * q, 2 * q, q * 0.28f); shadow (r * 0.7f); turn (p, body); Path l; l.addRoundedRectangle (-1.6f, -q * 0.92f, 3.2f, q * 0.85f, 1.6f); turn (l, mark); break;
        }
        case Knob::HexNut:
        {
            ticks (12, r * 0.90f, r, 1.4f, ink.withMultipliedAlpha (0.7f)); shadow (r * 0.76f); Path p; p.addPolygon ({}, 6, r * 0.82f, MathConstants<float>::pi / 6.0f); turn (p, body.darker (0.35f)); Path q; q.addPolygon ({}, 6, r * 0.74f, MathConstants<float>::pi / 6.0f); turn (q, body); g.setColour (body.darker (0.55f)); g.fillEllipse (disc (c, r * 0.36f)); g.setColour (body.brighter (0.4f)); g.drawEllipse (disc (c, r * 0.36f), 1.0f); Path l; l.addRectangle (-1.6f, -r * 0.70f, 3.2f, r * 0.32f); turn (l, mark); break;
        }
        case Knob::Orbit:
            g.setColour (rail); g.drawEllipse (disc (c, r * 0.86f), 1.4f); arc (r * 0.86f, start, a, 2.2f, on); g.setColour (body); g.fillEllipse (disc (c, r * 0.54f)); g.setColour (on.withMultipliedAlpha (0.25f)); g.fillEllipse (disc (at (r * 0.86f, a), r * 0.20f)); g.setColour (mark); g.fillEllipse (disc (at (r * 0.86f, a), r * 0.12f + 0.5f)); break;
        case Knob::Reel:
        {
            arc (r - 1.5f, start, end, 1.5f, rail); arc (r - 1.5f, start, a, 3.0f, on, false); shadow (r * 0.78f); dome (r * 0.82f, body, 0.18f); for (int k = 0; k < 3; ++k) { Path p; p.addPieSegment (Rectangle<float> (r * 1.36f, r * 1.36f).withCentre (Point<float>()), 0.55f + (float) k * 2.0944f, 1.55f + (float) k * 2.0944f, 0.42f); turn (p, panel.darker (0.45f).withMultipliedAlpha (al)); }
            g.setColour (body.brighter (0.5f)); g.fillEllipse (disc (c, r * 0.17f)); Path l; l.addRectangle (-1.5f, -r * 0.80f, 3.0f, r * 0.42f); turn (l, mark); break;
        }
        case Knob::Radar:
        {
            g.setColour (body); g.fillEllipse (disc (c, r * 0.96f)); g.setColour (rail); for (float q : { 0.32f, 0.64f, 0.96f }) g.drawEllipse (disc (c, r * q), 1.0f);
            for (int i = 0; i < 9; ++i) { const float a0 = a - 0.13f * (float) (i + 1); if (a0 < start - 0.2f) break; Path p; p.addPieSegment (disc (c, r * 0.94f), a0, a0 + 0.135f, 0); g.setColour (on.withMultipliedAlpha (0.55f * (1.0f - (float) i / 9.0f))); g.fillPath (p); }
            g.setColour (mark); g.drawLine ({ c, at (r * 0.94f, a) }, 2.0f); g.fillEllipse (disc (at (r * 0.94f, a), 2.6f)); break;
        }
        case Knob::Drop:
        {
            arc (r * 0.94f, start, end, 1.2f, rail); Path p; p.addCentredArc (0, 0, r * 0.56f, r * 0.56f, 0, 0.75f, MathConstants<float>::twoPi - 0.75f, true); p.quadraticTo (-r * 0.12f, -r * 0.66f, 0, -r * 0.92f); p.quadraticTo (r * 0.12f, -r * 0.66f, r * 0.56f * std::sin (0.75f), -r * 0.56f * std::cos (0.75f)); p.closeSubPath(); turn (p, on); g.setColour (body); g.fillEllipse (disc (c, r * 0.40f)); break;
        }
        case Knob::Fader:
        {
            const auto col = full.reduced (0.0f, 6.0f); const float top = col.getY() + 7, bot = col.getBottom() - 7, py = bot - pos * (bot - top), hw = jmin (24.0f, full.getWidth() * 0.34f);
            for (int i = 0; i <= 10; ++i) { const float ty = bot - (bot - top) * (float) i / 10.0f, tl = i % 5 == 0 ? 1.0f : 0.62f; g.setColour (ink.withMultipliedAlpha (i % 5 == 0 ? 0.7f : 0.35f)); g.drawLine (c.x - hw * tl, ty, c.x + hw * tl, ty, 1.0f); }
            g.setColour (mix (panel, Colours::black, 0.65f).withMultipliedAlpha (al)); g.fillRoundedRectangle (c.x - 2.5f, top - 4, 5, bot - top + 8, 2.5f); g.setColour (on); g.fillRoundedRectangle (c.x - 1.5f, py, 3, bot - py + 3, 1.5f);
            const auto cap = Rectangle<float> (hw * 1.5f, 15).withCentre ({ c.x, py }); g.setColour (Colours::black.withAlpha (0.35f * al)); g.fillRoundedRectangle (cap.translated (0, 2.5f), 3); g.setGradientFill (ColourGradient (body.brighter (0.35f), 0, cap.getY(), body.darker (0.3f), 0, cap.getBottom(), false)); g.fillRoundedRectangle (cap, 3); g.setColour (mark); g.fillRect (cap.withSizeKeepingCentre (cap.getWidth(), 2.2f)); break;
        }
        case Knob::Wheel:
        {
            const auto t = Rectangle<float> (jmin (30.0f, full.getWidth() * 0.4f), full.getHeight() - 10.0f).withCentre (c); g.setColour (Colours::black.withAlpha (0.55f * al)); g.fillRoundedRectangle (t.expanded (3), 5); ColourGradient cg (body.darker (0.75f), 0, t.getY(), body.darker (0.75f), 0, t.getBottom(), false); cg.addColour (0.5, body.brighter (0.3f)); g.setGradientFill (cg); g.fillRoundedRectangle (t, 3);
            for (int i = -9; i <= 9; ++i) { const float ph = ((float) i + std::fmod (pos * 9.0f, 1.0f)) * 0.165f; if (std::abs (ph) < 1.5f) { g.setColour (Colours::black.withAlpha (0.4f * al)); g.fillRect (t.getX(), c.y - std::sin (ph) * t.getHeight() * 0.5f, t.getWidth(), 1.4f); } }
            const auto bar = Rectangle<float> (4, t.getHeight()).withPosition (t.getRight() + 8, t.getY()); g.setColour (rail); g.fillRoundedRectangle (bar, 2); g.setColour (on); g.fillRoundedRectangle (bar.withTop (bar.getBottom() - jmax (4.0f, bar.getHeight() * pos)), 2); g.setColour (mark); g.fillRect (t.withHeight (2.2f).withY (t.getBottom() - 4 - pos * (t.getHeight() - 8))); break;
        }
        case Knob::Tank:
        {
            const auto t = Rectangle<float> (jmin (34.0f, full.getWidth() * 0.5f), full.getHeight() - 8.0f).withCentre (c); const float q = t.getWidth() * 0.5f; g.setColour (body); g.fillRoundedRectangle (t, q);
            { const Graphics::ScopedSaveState save (g); Path clip; clip.addRoundedRectangle (t.reduced (3), q - 3); g.reduceClipRegion (clip); g.setColour (on); g.fillRect (t.withTop (t.getBottom() - 3 - pos * (t.getHeight() - 6))); }
            g.setColour (mark); g.drawRoundedRectangle (t.reduced (0.7f), q, 1.4f); break;
        }
    }
}
} // namespace xazaui

#ifndef XAZA_VISUAL_FIRST   // solid controls also for windows without a live scene
 #include "Xaza3D.h"
#endif
