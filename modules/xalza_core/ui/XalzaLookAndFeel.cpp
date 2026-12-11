#if XALZA_HAS_ASSETS
 #include "BinaryData.h"
 #define XALZA_ASSET(name) juce::ImageCache::getFromMemory (BinaryData::name##_png, BinaryData::name##_pngSize)
#endif

namespace xalza
{
XalzaLookAndFeel::XalzaLookAndFeel()
{
   #if XALZA_HAS_KNOB_FILMSTRIP
    setKnobFilmstrip (XALZA_ASSET (knob_filmstrip), XALZA_KNOB_FRAMES);
   #endif
   #if XALZA_HAS_KNOB_BASE || XALZA_HAS_KNOB_POINTER
    juce::Image base, pointer;
    #if XALZA_HAS_KNOB_BASE
     base = XALZA_ASSET (knob_base);
    #endif
    #if XALZA_HAS_KNOB_POINTER
     pointer = XALZA_ASSET (knob_pointer);
    #endif
    setKnobLayers (base, pointer);
   #endif
   #if XALZA_HAS_PANEL_BACKGROUND
    setPanelBackground (XALZA_ASSET (panel_background));
   #endif

    setColour (juce::ResizableWindow::backgroundColourId, colours::background);
    setColour (juce::Slider::textBoxTextColourId, colours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0e1014));
    setColour (juce::Label::textColourId, colours::textDim);
    setColour (juce::TextButton::textColourOffId, colours::text);
    setColour (juce::TextButton::textColourOnId, colours::background);
    setColour (juce::TextButton::buttonColourId, colours::track);
    setColour (juce::TextButton::buttonOnColourId, colours::accent);
    setColour (juce::ToggleButton::textColourId, colours::text);
    setColour (juce::ToggleButton::tickColourId, colours::accent);
    setColour (juce::ToggleButton::tickDisabledColourId, colours::textDim);
}

void XalzaLookAndFeel::setKnobFilmstrip (juce::Image strip, int numFrames)
{
    filmstrip = strip;
    filmstripFrames = strip.isValid() ? juce::jmax (1, numFrames) : 0;
}

void XalzaLookAndFeel::setKnobLayers (juce::Image base, juce::Image pointer)
{
    knobBase = base;
    knobPointer = pointer;
}

void XalzaLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& slider)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto size = juce::jmin (area.getWidth(), area.getHeight());
    const auto bounds = juce::Rectangle<float> (size, size).withCentre (area.getCentre());

    if (filmstripFrames > 0)
    {
        const auto vertical = filmstrip.getHeight() > filmstrip.getWidth();
        const auto frameSize = vertical ? filmstrip.getWidth() : filmstrip.getHeight();
        const auto frame = juce::jlimit (0, filmstripFrames - 1, (int) std::round (pos * (float) (filmstripFrames - 1)));
        g.drawImage (filmstrip, bounds.toNearestInt().getX(), bounds.toNearestInt().getY(),
                     (int) size, (int) size,
                     vertical ? 0 : frame * frameSize, vertical ? frame * frameSize : 0,
                     frameSize, frameSize);
        return;
    }

    if (knobBase.isValid() || knobPointer.isValid())
    {
        // Value arc and ticks stay procedural so the value is always readable; the image is the cap.
        drawProceduralKnob (g, bounds, pos, startAngle, endAngle, slider.isMouseOverOrDragging(), false);
        const auto cap = bounds.reduced (bounds.getWidth() * 0.16f);
        const auto angle = startAngle + pos * (endAngle - startAngle);
        if (knobBase.isValid())
            g.drawImage (knobBase, cap, juce::RectanglePlacement::centred);
        if (knobPointer.isValid())
        {
            const auto scale = cap.getWidth() / (float) knobPointer.getWidth();
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImageTransformed (knobPointer,
                juce::AffineTransform::translation (-knobPointer.getWidth() * 0.5f, -knobPointer.getHeight() * 0.5f)
                    .scaled (scale)
                    .rotated (angle)
                    .translated (cap.getCentreX(), cap.getCentreY()));
        }
        return;
    }

    drawProceduralKnob (g, bounds, pos, startAngle, endAngle, slider.isMouseOverOrDragging(), true);
}

// Light comes from the top-left. Highlights stay fixed while the cap rotates, like a real knob.
void XalzaLookAndFeel::drawProceduralKnob (juce::Graphics& g, juce::Rectangle<float> bounds, float pos,
                                           float startAngle, float endAngle, bool hover, bool drawCap)
{
    using juce::Colour;
    const auto centre = bounds.getCentre();
    const auto radius = bounds.getWidth() * 0.5f;
    const auto angle = startAngle + pos * (endAngle - startAngle);
    const auto accent = colours::accent;

    // 1. scale ticks
    const auto tickOuter = radius * 0.98f, tickInner = radius * 0.90f;
    for (int i = 0; i <= 10; ++i)
    {
        const auto a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        const auto lit = (float) i / 10.0f <= pos + 1.0e-4f;
        g.setColour (lit ? accent.withAlpha (0.9f) : colours::textDim.withAlpha (0.35f));
        g.drawLine ({ centre.getPointOnCircumference (tickInner, a), centre.getPointOnCircumference (tickOuter, a) },
                    i % 5 == 0 ? 2.0f : 1.2f);
    }

    // 2. value arc with glow (several strokes, widening and fading)
    const auto arcR = radius * 0.82f;
    const auto arcW = juce::jmax (2.5f, radius * 0.07f);
    juce::Path track, value;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (Colour (0xff0b0c0f));
    g.strokePath (track, juce::PathStrokeType (arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (accent.withAlpha (0.10f * (hover ? 1.6f : 1.0f)));
        g.strokePath (value, juce::PathStrokeType (arcW + (float) i * arcW * 0.9f,
                                                   juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setGradientFill (juce::ColourGradient (accent.brighter (0.4f), centre.getPointOnCircumference (arcR, startAngle),
                                             accent, centre.getPointOnCircumference (arcR, angle), false));
    g.strokePath (value, juce::PathStrokeType (arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (! drawCap)
        return;

    // 3. drop shadow under the knob (offset down-right, away from the light)
    const auto bodyR = radius * 0.68f;
    const auto body = juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre);
    {
        const auto sc = centre.translated (bodyR * 0.10f, bodyR * 0.16f);
        juce::ColourGradient shadow (juce::Colours::black.withAlpha (0.75f), sc,
                                     juce::Colours::transparentBlack, sc.translated (bodyR * 1.25f, 0.0f), true);
        shadow.addColour (0.7, juce::Colours::black.withAlpha (0.45f));
        g.setGradientFill (shadow);
        g.fillEllipse (body.expanded (bodyR * 0.25f).translated (bodyR * 0.10f, bodyR * 0.16f));
    }

    // 4. skirt: dark knurled ring with bevel
    g.setGradientFill (juce::ColourGradient (Colour (0xff4a4f5a), body.getTopLeft(),
                                             Colour (0xff0d0e11), body.getBottomRight(), false));
    g.fillEllipse (body);
    {
        const auto knurlR1 = bodyR * 0.86f, knurlR2 = bodyR * 0.99f;
        for (int i = 0; i < 48; ++i)   // grip ridges rotate with the knob
        {
            const auto a = angle + juce::MathConstants<float>::twoPi * (float) i / 48.0f;
            const auto lightness = 0.5f + 0.5f * std::cos (a + juce::MathConstants<float>::pi * 0.25f);
            g.setColour (juce::Colours::white.withAlpha (0.05f + 0.12f * lightness));
            g.drawLine ({ centre.getPointOnCircumference (knurlR1, a), centre.getPointOnCircumference (knurlR2, a) }, 1.0f);
        }
    }

    // 5. cap: brushed metal with radial gradient + concentric brushing
    const auto capR = bodyR * 0.82f;
    const auto cap = juce::Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (centre);
    {
        juce::ColourGradient metal (Colour (0xffd9dde4), cap.getTopLeft().translated (capR * 0.35f, capR * 0.25f),
                                    Colour (0xff3b3f48), cap.getBottomRight(), true);
        metal.addColour (0.45, Colour (0xff9aa0ab));
        metal.addColour (0.8, Colour (0xff555a65));
        g.setGradientFill (metal);
        g.fillEllipse (cap);

        juce::Random rng (1234);   // fixed seed: stable brushing pattern
        for (float r = capR * 0.08f; r < capR; r += 1.3f)
        {
            g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.035f + rng.nextFloat() * 0.03f));
            g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (centre), 0.7f);
        }

        // anisotropic specular streak along the light axis (characteristic of brushed metal)
        juce::Path streak;
        streak.addEllipse (-capR * 0.18f, -capR, capR * 0.36f, capR * 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.35f), centre,
                                                 juce::Colours::white.withAlpha (0.0f), centre.translated (0.0f, capR), true));
        g.saveState();
        juce::Path clip;
        clip.addEllipse (cap);
        g.reduceClipRegion (clip);
        g.fillPath (streak, juce::AffineTransform::rotation (-juce::MathConstants<float>::pi * 0.25f).translated (centre));
        g.restoreState();
    }

    // 6. bevel: bright rim top-left, dark rim bottom-right
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.55f), cap.getTopLeft(),
                                             juce::Colours::black.withAlpha (0.6f), cap.getBottomRight(), false));
    g.drawEllipse (cap.reduced (0.75f), 1.5f);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawEllipse (body, 1.0f);

    // 7. pointer: engraved groove + glowing accent line
    const auto p1 = centre.getPointOnCircumference (capR * 0.35f, angle);
    const auto p2 = centre.getPointOnCircumference (capR * 0.90f, angle);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawLine ({ p1.translated (0.8f, 1.0f), p2.translated (0.8f, 1.0f) }, juce::jmax (2.5f, capR * 0.09f));
    g.setColour (accent.withAlpha (0.35f));
    g.drawLine ({ p1, p2 }, juce::jmax (4.0f, capR * 0.14f));
    g.setColour (accent.brighter (0.5f));
    g.drawLine ({ p1, p2 }, juce::jmax (1.8f, capR * 0.06f));
}

void XalzaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base,
                                             bool highlighted, bool down)
{
    auto c = base;
    if (down) c = c.brighter (0.2f);
    else if (highlighted) c = c.brighter (0.1f);
    g.setColour (c);
    g.fillRoundedRectangle (b.getLocalBounds().toFloat().reduced (1.0f), 4.0f);
}

Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& name)
    : attachment (state, paramId, slider)
{
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
    label.setText (name.toUpperCase(), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    addAndMakeVisible (slider);
    addAndMakeVisible (label);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (18));
    slider.setBounds (r);
}

juce::Rectangle<int> drawHeader (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title,
                                 const XalzaLookAndFeel* lnf)
{
    if (lnf != nullptr && lnf->getPanelBackground().isValid())
    {
        g.drawImage (lnf->getPanelBackground(), bounds.toFloat(), juce::RectanglePlacement::fillDestination);
        auto rest = bounds;
        rest.removeFromTop (40);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.setFont (juce::FontOptions (16.0f));
        g.drawText (title, bounds.removeFromTop (40).reduced (14, 0), juce::Justification::centredRight);
        return rest;
    }

    g.setGradientFill (juce::ColourGradient (colours::panel.brighter (0.05f), bounds.getTopLeft().toFloat(),
                                             colours::background.darker (0.3f), bounds.getBottomLeft().toFloat(), false));
    g.fillRect (bounds);
    auto header = bounds.removeFromTop (40);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff262a33), header.getTopLeft().toFloat(),
                                             colours::panel, header.getBottomLeft().toFloat(), false));
    g.fillRect (header);
    g.setColour (colours::accent.withAlpha (0.6f));
    g.fillRect (header.removeFromBottom (1).toFloat());
    g.setColour (colours::accent);
    g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    g.drawText ("XALZA", header.reduced (14, 0), juce::Justification::centredLeft);
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (16.0f));
    g.drawText (title, header.reduced (14, 0), juce::Justification::centredRight);
    return bounds;
}
} // namespace xalza
