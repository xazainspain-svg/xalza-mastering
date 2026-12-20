#if XALZA_HAS_ASSETS
 #include "BinaryData.h"
 #define XALZA_ASSET(name) juce::ImageCache::getFromMemory (BinaryData::name##_png, BinaryData::name##_pngSize)
#endif

namespace xalza
{
namespace fonts
{
    juce::FontOptions label (float height)
    {
        return juce::FontOptions (height, juce::Font::bold).withKerningFactor (0.12f);
    }

    juce::FontOptions mono (float height)
    {
        return juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height, juce::Font::plain);
    }
}

namespace
{
    /** Fine matte grain, generated once per size and cached. Breaks the flat digital look. */
    juce::Image grainTexture (int w, int h, juce::Colour base, float amount)
    {
        const auto key = (juce::int64) w * 100003 + h + (juce::int64) base.getARGB() * 7;
        if (auto cached = juce::ImageCache::getFromHashCode (key); cached.isValid())
            return cached;

        juce::Image img (juce::Image::RGB, w, h, false);
        juce::Random rng (42);
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const auto n = (rng.nextFloat() - 0.5f) * amount;
                bd.setPixelColour (x, y, n > 0 ? base.brighter (n) : base.darker (-n));
            }
        juce::ImageCache::addImageToCache (img, key);
        return img;
    }
}

XalzaLookAndFeel::XalzaLookAndFeel()
{
    using namespace colours;
    setColour (juce::ResizableWindow::backgroundColourId, chassis);
    setColour (juce::Slider::textBoxTextColourId, phosphor);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, crtBlack);
    setColour (juce::Slider::textBoxHighlightColourId, crtGrid);
    setColour (juce::Label::textColourId, textDark);
    setColour (juce::TextButton::textColourOffId, textLight);
    setColour (juce::TextButton::textColourOnId, textLight);
    setColour (juce::TextButton::buttonColourId, button);
    setColour (juce::TextButton::buttonOnColourId, button);
    setColour (juce::ToggleButton::textColourId, textDark);
    setColour (juce::ToggleButton::tickColourId, green);
    setColour (juce::ComboBox::backgroundColourId, crtBlack);
    setColour (juce::ComboBox::textColourId, phosphor);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::arrowColourId, green);
    setColour (juce::PopupMenu::backgroundColourId, crtBlack);
    setColour (juce::PopupMenu::textColourId, phosphor);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, crtGrid);
    setColour (juce::PopupMenu::highlightedTextColourId, phosphor);
    setColour (juce::TextEditor::backgroundColourId, crtBlack);
    setColour (juce::TextEditor::textColourId, phosphor);
    if (flatFinish)
    {
        setColour (juce::Slider::textBoxOutlineColourId, edge);
        setColour (juce::Slider::textBoxHighlightColourId, greenDim);
        setColour (juce::ComboBox::outlineColourId, edge);
        setColour (juce::ComboBox::textColourId, textLight);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, textLight);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, greenDim);
        setColour (juce::PopupMenu::highlightedTextColourId, textLight);
        setColour (juce::TextEditor::outlineColourId, edge);
        setColour (juce::TextEditor::focusedOutlineColourId, green);
    }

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
                                         float startAngle, float endAngle, juce::Slider&)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto size = juce::jmin (area.getWidth(), area.getHeight());
    const auto bounds = juce::Rectangle<float> (size, size).withCentre (area.getCentre());

    if (filmstripFrames > 0)
    {
        const auto vertical = filmstrip.getHeight() > filmstrip.getWidth();
        const auto frameSize = vertical ? filmstrip.getWidth() : filmstrip.getHeight();
        const auto frame = juce::jlimit (0, filmstripFrames - 1, (int) std::round (pos * (float) (filmstripFrames - 1)));
        const auto b = bounds.toNearestInt();
        g.drawImage (filmstrip, b.getX(), b.getY(), b.getWidth(), b.getHeight(),
                     vertical ? 0 : frame * frameSize, vertical ? frame * frameSize : 0, frameSize, frameSize);
        return;
    }

    const auto layered = knobBase.isValid() || knobPointer.isValid();
    drawPolymerKnob (g, bounds, pos, startAngle, endAngle, ! layered);

    if (layered)
    {
        const auto cap = bounds.reduced (bounds.getWidth() * 0.2f);
        const auto angle = startAngle + pos * (endAngle - startAngle);
        if (knobBase.isValid())
            g.drawImage (knobBase, cap, juce::RectanglePlacement::centred);
        if (knobPointer.isValid())
        {
            const auto scale = cap.getWidth() / (float) knobPointer.getWidth();
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImageTransformed (knobPointer,
                juce::AffineTransform::translation (-knobPointer.getWidth() * 0.5f, -knobPointer.getHeight() * 0.5f)
                    .scaled (scale).rotated (angle).translated (cap.getCentreX(), cap.getCentreY()));
        }
    }
}

// Matte polymer knob. Light from the top; no specular highlights, only soft diffuse shading
// and ambient occlusion. The value is shown by a ring of green LEDs set into the chassis.
void XalzaLookAndFeel::drawPolymerKnob (juce::Graphics& g, juce::Rectangle<float> bounds, float pos,
                                        float startAngle, float endAngle, bool drawCap)
{
    using namespace colours;
    const auto centre = bounds.getCentre();
    const auto radius = bounds.getWidth() * 0.5f;
    const auto angle = startAngle + pos * (endAngle - startAngle);

    if (flatFinish)
    {
        // graphite flat knob: thin track, green value arc, matte cap with a light pointer
        const auto r = radius - juce::jmax (3.0f, radius * 0.06f);
        const auto stroke = juce::jmax (3.0f, radius * 0.085f);
        juce::Path track, value;
        track.addCentredArc (centre.x, centre.y, r, r, 0.0f, startAngle, endAngle, true);
        g.setColour (arcTrack);
        g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (pos > 0.0005f)
        {
            value.addCentredArc (centre.x, centre.y, r, r, 0.0f, startAngle, angle, true);
            g.setColour (green);
            g.strokePath (value, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        if (! drawCap)
            return;
        const auto cap = juce::Rectangle<float> (r * 1.36f, r * 1.36f).withCentre (centre);
        g.setColour (knob);
        g.fillEllipse (cap);
        g.setColour (edge);
        g.drawEllipse (cap, 1.0f);
        g.setColour (textLight);
        g.drawLine ({ centre.getPointOnCircumference (r * 0.22f, angle), centre.getPointOnCircumference (r * 0.62f, angle) },
                    juce::jmax (2.0f, r * 0.05f));
        return;
    }

    // 1. scale ticks engraved in the chassis
    for (int i = 0; i <= 10; ++i)
    {
        const auto a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        g.setColour (textDark.withAlpha (0.7f));
        g.drawLine ({ centre.getPointOnCircumference (radius * 0.99f, a), centre.getPointOnCircumference (radius * (i % 5 == 0 ? 0.90f : 0.93f), a) },
                    i % 5 == 0 ? 1.6f : 1.0f);
    }

    // 2. recessed track + green light-pipe arc (the only emissive element on the knob)
    const auto arcR = radius * 0.84f;
    const auto arcW = juce::jmax (2.0f, radius * 0.055f);
    juce::Path track, value;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (colours::arcTrack);
    g.strokePath (track, juce::PathStrokeType (arcW + 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    if (pos > 0.0005f)
    {
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, startAngle + pos * (endAngle - startAngle), true);
        g.setColour (green.withAlpha (0.20f));
        g.strokePath (value, juce::PathStrokeType (arcW * 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        g.setColour (green);
        g.strokePath (value, juce::PathStrokeType (arcW, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }

    if (! drawCap)
        return;

    const auto bodyR = radius * 0.70f;
    const auto body = juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre);

    // 2. ambient occlusion: soft, wide, centred slightly below (light from above)
    {
        const auto c = centre.translated (0.0f, bodyR * 0.10f);
        juce::ColourGradient ao (juce::Colours::black.withAlpha (0.45f), c,
                                 juce::Colours::transparentBlack, c.translated (bodyR * 1.22f, 0.0f), true);
        ao.addColour (0.78, juce::Colours::black.withAlpha (0.30f));
        g.setGradientFill (ao);
        g.fillEllipse (body.expanded (bodyR * 0.22f).translated (0.0f, bodyR * 0.10f));
    }

    // 3. side wall (seen as a ring because of the slight perspective): darker, fine knurling
    g.setGradientFill (juce::ColourGradient (knob.brighter (0.18f), body.getCentreX(), body.getY(),
                                             knob.darker (0.55f), body.getCentreX(), body.getBottom(), false));
    g.fillEllipse (body);
    for (int i = 0; i < 60; ++i)
    {
        const auto a = angle + juce::MathConstants<float>::twoPi * (float) i / 60.0f;
        const auto shade = 0.5f + 0.5f * -std::cos (a);   // ridges on top catch a bit more light
        g.setColour (juce::Colours::black.withAlpha (0.10f + 0.10f * (1.0f - shade)));
        g.drawLine ({ centre.getPointOnCircumference (bodyR * 0.88f, a), centre.getPointOnCircumference (bodyR * 0.995f, a) }, 1.0f);
    }

    // 4. top face: flat matte disc, very low contrast diffuse gradient + subtle concave dish
    const auto capR = bodyR * 0.80f;
    const auto cap = juce::Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (centre.translated (0.0f, -bodyR * 0.04f));
    g.setGradientFill (juce::ColourGradient (knob.brighter (0.22f), cap.getCentreX(), cap.getY(),
                                             knob.darker (0.12f), cap.getCentreX(), cap.getBottom(), false));
    g.fillEllipse (cap);
    {
        juce::ColourGradient dish (juce::Colours::black.withAlpha (0.10f), cap.getCentre().translated (0.0f, -capR * 0.25f),
                                   juce::Colours::transparentBlack, cap.getCentre().translated (capR * 0.6f, 0.0f), true);
        g.setGradientFill (dish);
        g.fillEllipse (cap.reduced (capR * 0.2f));
    }
    // matte edge definition: faint lighter lip on top, darker crease at the bottom
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f), cap.getCentreX(), cap.getY(),
                                             juce::Colours::black.withAlpha (0.35f), cap.getCentreX(), cap.getBottom(), false));
    g.drawEllipse (cap, 1.2f);

    // 5. indicator: engraved groove filled with light paint
    const auto capCentre = cap.getCentre();
    const auto p1 = capCentre.getPointOnCircumference (capR * 0.30f, angle);
    const auto p2 = capCentre.getPointOnCircumference (capR * 0.92f, angle);
    const auto width = juce::jmax (2.0f, capR * 0.09f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawLine ({ p1.translated (0.0f, -0.8f), p2.translated (0.0f, -0.8f) }, width + 1.0f);
    g.setColour (green.withAlpha (0.25f));
    g.drawLine ({ p1, p2 }, width * 2.2f);
    g.setColour (green);
    g.drawLine ({ p1, p2 }, width);
}

void XalzaLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                             bool highlighted, bool down)
{
    using namespace colours;
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    if (flatFinish)
    {
        const auto lit = b.getClickingTogglesState() && b.getToggleState();
        g.setColour (lit ? greenDim : (down ? button.brighter (0.08f) : button));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (lit ? green : (highlighted ? textDark : edge));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
        return;
    }
    const auto pressed = down || b.getToggleState();
    const auto depth = pressed ? 1.0f : 3.0f;

    // well in the chassis
    g.setColour (textDark.withAlpha (0.55f));
    g.fillRoundedRectangle (r.expanded (1.5f), 4.0f);

    // shadow (shorter when pressed)
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0.0f, depth), 3.5f);

    // cap
    auto cap = r.withTrimmedBottom (depth).translated (0.0f, pressed ? 1.0f : 0.0f);
    const auto lit = b.getClickingTogglesState() && b.getToggleState();
    const auto face = lit ? green : button;
    if (lit)
    {
        g.setColour (green.withAlpha (0.22f));
        g.fillRoundedRectangle (cap.expanded (3.0f), 5.0f);
    }
    g.setGradientFill (juce::ColourGradient (face.brighter (highlighted ? 0.18f : 0.08f), cap.getX(), cap.getY(),
                                             face.darker (0.25f), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawLine (cap.getX() + 3.0f, cap.getY() + 0.8f, cap.getRight() - 3.0f, cap.getY() + 0.8f, 1.0f);

}

void XalzaLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    const auto pressed = down || b.getToggleState();
    auto r = colours::flatFinish ? b.getLocalBounds().reduced (2)
                                 : b.getLocalBounds().reduced (2).withTrimmedBottom (pressed ? 1 : 3).translated (0, pressed ? 1 : 0);
    const auto lit = b.getClickingTogglesState() && b.getToggleState();
    const auto ink = lit ? colours::litText
                         : (colours::flatFinish && b.getClickingTogglesState() ? colours::textDark : colours::textLight);
    g.setColour (ink.withAlpha (b.isEnabled() ? 0.9f : 0.4f));
    g.setFont (fonts::label (juce::jmin (12.0f, (float) r.getHeight() * 0.5f)));
    // narrow buttons squeeze the label slightly instead of cutting it to "MEASU..."
    g.drawFittedText (b.getButtonText().toUpperCase(), r.reduced (3, 0), juce::Justification::centred, 1, 0.7f);
}

void XalzaLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool down)
{
    // Rendered as a physical latching button with LED
    auto& tb = reinterpret_cast<juce::Button&> (b);
    juce::ignoreUnused (tb);
    using namespace colours;
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const auto on = b.getToggleState();
    if (flatFinish)
    {
        g.setColour (on ? greenDim : (down ? button.brighter (0.08f) : button));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (on ? green : (highlighted ? textDark : edge));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setColour (on ? textLight : textDark);
        g.setFont (fonts::label (juce::jmin (12.0f, r.getHeight() * 0.5f)));
        g.drawFittedText (b.getButtonText().toUpperCase(), r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
        return;
    }
    const auto depth = (down || on) ? 1.0f : 3.0f;
    g.setColour (textDark.withAlpha (0.55f));
    g.fillRoundedRectangle (r.expanded (1.5f), 4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0.0f, depth), 3.5f);
    auto cap = r.withTrimmedBottom (depth).translated (0.0f, (down || on) ? 1.0f : 0.0f);
    g.setGradientFill (juce::ColourGradient (button.brighter (highlighted ? 0.28f : 0.18f), cap.getX(), cap.getY(),
                                             button.darker (0.25f), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 3.0f);

    const auto led = juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ cap.getX() + 9.0f, cap.getCentreY() });
    if (on)
    {
        g.setColour (green.withAlpha (0.25f));
        g.fillEllipse (led.expanded (3.0f));
    }
    g.setColour (on ? green : colours::ledOff);
    g.fillEllipse (led);

    g.setColour (textLight.withAlpha (0.9f));
    g.setFont (fonts::label (juce::jmin (12.0f, cap.getHeight() * 0.5f)));
    g.drawText (b.getButtonText().toUpperCase(), cap.withTrimmedLeft (16.0f), juce::Justification::centred);
}

void XalzaLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    // small recessed CRT-style readout
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    if (colours::flatFinish)
    {
        g.setColour (colours::panel);
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (colours::edge);
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
    }
    else
    {
        g.setColour (colours::textDark.withAlpha (0.6f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (colours::crtBlack);
        g.fillRoundedRectangle (r.reduced (1.5f), 2.5f);
    }
    juce::Path arrow;
    const auto ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (colours::green);
    g.fillPath (arrow);
}

juce::Font XalzaLookAndFeel::getComboBoxFont (juce::ComboBox&)  { return juce::Font (fonts::mono (13.0f)); }
juce::Font XalzaLookAndFeel::getLabelFont (juce::Label&)        { return juce::Font (fonts::mono (13.0f)); }

juce::Label* XalzaLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::Font (fonts::mono (13.0f)));
    l->setJustificationType (juce::Justification::centred);
    if (colours::flatFinish)
    {
        l->setColour (juce::Label::outlineColourId, colours::edge);
        l->setColour (juce::Label::backgroundColourId, colours::crtBlack);
    }
    return l;
}

// ---- Knob component ----------------------------------------------------------------------------
Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& name)
    : caption (name.toUpperCase()), attachment (state, paramId, slider)
{
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 20);
    addAndMakeVisible (slider);
}

void Knob::paint (juce::Graphics& g)
{
    drawEngravedText (g, caption, getLocalBounds().removeFromTop (18).toFloat(), juce::Justification::centred, 11.0f);
}

void Knob::resized()
{
    slider.setBounds (getLocalBounds().withTrimmedTop (18));
}

// ---- chassis helpers ---------------------------------------------------------------------------
void drawEngravedText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                       juce::Justification just, float height, bool onDarkSurface)
{
    g.setFont (fonts::label (height));
    if (colours::flatFinish)   // printed captions, no relief
    {
        g.setColour (colours::textDark);
        g.drawText (text, area, just, false);
        return;
    }
    // light catch on the lower edge of the groove, then the groove itself
    if (colours::darkFinish)   // printed on a dark finish: light ink over a soft drop shadow
        g.setColour (juce::Colours::black.withAlpha (0.55f));
    else
        g.setColour (juce::Colours::white.withAlpha (onDarkSurface ? 0.10f : 0.22f));
    g.drawText (text, area.translated (0.0f, 1.0f), just, false);
    g.setColour (onDarkSurface ? colours::textLight.withAlpha (0.75f) : colours::textDark.withAlpha (colours::darkFinish ? 0.95f : 0.85f));
    g.drawText (text, area, just, false);
}

void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, float angle)
{
    if (colours::flatFinish)
        return;   // flat finish: no exposed hardware
    const auto head = juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.35f));                       // countersink
    g.fillEllipse (head.expanded (1.5f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8a8e8b), head.getCentreX(), head.getY(),
                                             juce::Colour (0xff4d514e), head.getCentreX(), head.getBottom(), false));
    g.fillEllipse (head);
    juce::Path slot;                                                            // hex socket
    for (int i = 0; i < 6; ++i)
    {
        const auto p = c.getPointOnCircumference (r * 0.45f, angle + juce::MathConstants<float>::twoPi * (float) i / 6.0f);
        i == 0 ? slot.startNewSubPath (p) : slot.lineTo (p);
    }
    slot.closeSubPath();
    g.setColour (juce::Colour (0xff1c1f1d));
    g.fillPath (slot);
}

void drawReadoutWell (juce::Graphics& g, juce::Rectangle<float> d)
{
    if (colours::flatFinish)
    {
        g.setColour (colours::crtBlack);
        g.fillRoundedRectangle (d, 3.0f);
        g.setColour (colours::edge);
        g.drawRoundedRectangle (d, 3.0f, 1.0f);
        return;
    }
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (d, 4.0f);
    g.setColour (colours::crtBlack);
    g.fillRoundedRectangle (d.reduced (2.0f), 3.0f);
}

void drawDisplayFrame (juce::Graphics& g, juce::Rectangle<float> frame, juce::Rectangle<float> screen, float corner)
{
    if (colours::flatFinish)
    {
        g.setColour (colours::panel);
        g.fillRoundedRectangle (frame, 4.0f);
        g.setColour (colours::edge);
        g.drawRoundedRectangle (frame, 4.0f, 1.0f);
        g.setColour (colours::crtBlack);
        g.fillRoundedRectangle (screen, 3.0f);
        g.setColour (colours::edge);
        g.drawRoundedRectangle (screen, 3.0f, 1.0f);
        return;
    }
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (frame, corner + 2.0f);
    g.setColour (colours::crtBlack);
    g.fillRoundedRectangle (screen, corner);
}

void drawInsetPanel (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    if (colours::flatFinish)
    {
        g.setColour (colours::panel);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (colours::edge);
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        return;
    }
    g.setColour (juce::Colours::white.withAlpha (0.18f));                       // lit lower lip
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), corner);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r, corner);
    const auto inner = r.reduced (1.0f);
    g.drawImage (grainTexture (juce::jmax (1, (int) inner.getWidth()), juce::jmax (1, (int) inner.getHeight()),
                               colours::panel, 0.05f),
                 inner, juce::RectanglePlacement::stretchToFit);
    // inner shadow from the top edge
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), inner.getX(), inner.getY(),
                                             juce::Colours::transparentBlack, inner.getX(), inner.getY() + 10.0f, false));
    g.fillRect (inner.withHeight (10.0f));
}

juce::Rectangle<int> drawChassis (juce::Graphics& g, juce::Rectangle<int> bounds,
                                  const juce::String& product, const juce::String& subtitle)
{
    using namespace colours;
    if (flatFinish)
    {
        g.setColour (chassis);
        g.fillRect (bounds);
        auto area = bounds.reduced (28, 8);
        auto header = area.removeFromTop (34).toFloat();
        g.setColour (textLight);
        g.setFont (fonts::label (20.0f));
        g.drawText ("XAZA", header.removeFromLeft (70.0f), juce::Justification::centredLeft, false);
        g.setColour (green);
        g.setFont (fonts::label (14.0f));
        g.drawText (product.toUpperCase(), header.removeFromLeft (260.0f), juce::Justification::centredLeft, false);
        g.setColour (textDark);
        g.setFont (fonts::label (10.0f));
        g.drawText (subtitle.toUpperCase(), header, juce::Justification::centredRight, false);
        g.setColour (edge);
        g.fillRect ((float) bounds.getX(), (float) area.getY() + 1.0f, (float) bounds.getWidth(), 1.0f);
        return area.withTrimmedTop (8).withTrimmedBottom (10);
    }
    g.drawImageAt (grainTexture (bounds.getWidth(), bounds.getHeight(), chassis, 0.045f), bounds.getX(), bounds.getY());

    // very soft top-light falloff (matte, no sheen)
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.05f), 0.0f, (float) bounds.getY(),
                                             juce::Colours::black.withAlpha (0.10f), 0.0f, (float) bounds.getBottom(), false));
    g.fillRect (bounds);

    // panel edges
    const auto r = bounds.toFloat();
    g.setColour (juce::Colours::white.withAlpha (0.20f));
    g.drawLine (r.getX(), r.getY() + 0.5f, r.getRight(), r.getY() + 0.5f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawLine (r.getX(), r.getBottom() - 0.5f, r.getRight(), r.getBottom() - 0.5f, 1.0f);

    // screws
    const auto inset = 12.0f;
    drawScrew (g, { r.getX() + inset, r.getY() + inset }, 5.0f, 0.3f);
    drawScrew (g, { r.getRight() - inset, r.getY() + inset }, 5.0f, 1.1f);
    drawScrew (g, { r.getX() + inset, r.getBottom() - inset }, 5.0f, 0.8f);
    drawScrew (g, { r.getRight() - inset, r.getBottom() - inset }, 5.0f, 0.1f);

    // header: engraved brand + product
    auto area = bounds.reduced (28, 8);
    auto header = area.removeFromTop (34).toFloat();
    drawEngravedText (g, "XAZA", header.removeFromLeft (70.0f), juce::Justification::centredLeft, 20.0f);
    drawEngravedText (g, product.toUpperCase(), header.removeFromLeft (260.0f), juce::Justification::centredLeft, 14.0f);
    drawEngravedText (g, subtitle.toUpperCase(), header, juce::Justification::centredRight, 10.0f);

    // engraved separator line
    const auto y = (float) area.getY() + 1.0f;
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawLine ((float) area.getX(), y, (float) area.getRight(), y, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawLine ((float) area.getX(), y + 1.0f, (float) area.getRight(), y + 1.0f, 1.0f);

    return area.withTrimmedTop (8).withTrimmedBottom (10);
}

juce::Rectangle<int> drawHeader (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title,
                                 const XalzaLookAndFeel* lnf)
{
    if (lnf != nullptr && lnf->getPanelBackground().isValid())
        g.drawImage (lnf->getPanelBackground(), bounds.toFloat(), juce::RectanglePlacement::fillDestination);
    else
        return drawChassis (g, bounds, title, "Mastering Engine MX-2026");
    auto rest = bounds;
    rest.removeFromTop (40);
    return rest;
}
} // namespace xalza
