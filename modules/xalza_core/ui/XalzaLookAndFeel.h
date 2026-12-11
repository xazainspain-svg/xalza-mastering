#pragma once

namespace xalza
{
/** XAZA MX-2026 palette. Everything is matte; only the CRT may glow. */
namespace colours
{
    const juce::Colour chassis    { 0xff777b78 };
    const juce::Colour panel      { 0xff555956 };
    const juce::Colour knob       { 0xff343835 };
    const juce::Colour button     { 0xff282c29 };
    const juce::Colour textDark   { 0xff161916 };
    const juce::Colour textLight  { 0xffd0d5d0 };
    const juce::Colour green      { 0xff43e65b };
    const juce::Colour phosphor   { 0xff65ff75 };
    const juce::Colour crtBlack   { 0xff031009 };
    const juce::Colour crtGrid    { 0xff12351b };

    // aliases used by older components
    const juce::Colour background = chassis;
    const juce::Colour track      = button;
    const juce::Colour accent     = green;
    const juce::Colour text       = textLight;
    const juce::Colour textDim    = textDark.withAlpha (0.75f);
    const juce::Colour good       = green;
    const juce::Colour warn       = green;
    const juce::Colour hot        = phosphor;
}

namespace fonts
{
    /** Technical label font (engraved captions). */
    juce::FontOptions label (float height);
    /** Monospaced readout font (values, CRT text). */
    juce::FontOptions mono (float height);
}

/** Shared look & feel for the whole XAZA family: matte polymer knobs with a green LED ring,
    physical push buttons, engraved labels. */
class XalzaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    XalzaLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    /** Pre-rendered knob strip (frame 0 = minimum), e.g. from Blender. Invalid image = procedural. */
    void setKnobFilmstrip (juce::Image strip, int numFrames);
    /** Two-layer knob: static base + pointer drawn at 12 o'clock and rotated with the value. */
    void setKnobLayers (juce::Image base, juce::Image pointer);
    void setPanelBackground (juce::Image image)   { panelBackground = image; }
    const juce::Image& getPanelBackground() const { return panelBackground; }

private:
    void drawPolymerKnob (juce::Graphics&, juce::Rectangle<float> bounds, float pos,
                          float startAngle, float endAngle, bool drawCap);

    juce::Image filmstrip, knobBase, knobPointer, panelBackground;
    int filmstripFrames = 0;
};

/** Physical push button: square, raised, with a green status LED when toggled on. */
class HardButton : public juce::TextButton
{
public:
    explicit HardButton (const juce::String& text, bool toggle = false)
        : juce::TextButton (text) { setClickingTogglesState (toggle); }
};

/** Rotary knob with engraved caption above and the value readout below. */
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& name);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::String caption;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

class XalzaLookAndFeel;

// ---- chassis drawing helpers -------------------------------------------------------------------
/** Matte chassis with screws and the engraved product name. Returns the usable area. */
juce::Rectangle<int> drawChassis (juce::Graphics&, juce::Rectangle<int> bounds,
                                  const juce::String& product, const juce::String& subtitle);
/** Recessed secondary panel (#555956) with soft inner shadow. */
void drawInsetPanel (juce::Graphics&, juce::Rectangle<float> area, float corner = 6.0f);
/** Text that looks engraved into the surface (dark fill, light lower edge). */
void drawEngravedText (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area,
                       juce::Justification just, float height, bool onDarkSurface = false);
/** Recessed screw head. */
void drawScrew (juce::Graphics&, juce::Point<float> centre, float radius, float angle = 0.6f);

/** Kept for compatibility: same as drawChassis with the XAZA brand. */
juce::Rectangle<int> drawHeader (juce::Graphics&, juce::Rectangle<int> bounds, const juce::String& title,
                                 const XalzaLookAndFeel* lnf = nullptr);
} // namespace xalza
