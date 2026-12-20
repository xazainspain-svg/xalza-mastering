#pragma once

namespace xalza
{
/** XAZA palettes. Everything is matte; only the accent light may glow. */
namespace colours
{
   #if XAZA_THEME_MIX
    constexpr bool flatFinish = false;   // raised hardware look
    const juce::Colour edge       { 0xff3a3b40 };
    const juce::Colour greenDim   { 0xff7a4d1a };
    // XAZA MIX finish: dark anodised console, silk-screened labels, warm amber light and CRT
    constexpr bool darkFinish = true;
    const juce::Colour chassis    { 0xff2c2d30 };
    const juce::Colour panel      { 0xff1e1f22 };
    const juce::Colour knob       { 0xff4a4b50 };
    const juce::Colour button     { 0xff151618 };
    const juce::Colour textDark   { 0xffb9b1a2 };   // labels printed on the chassis
    const juce::Colour textLight  { 0xffefe6d4 };
    const juce::Colour green      { 0xffffa236 };   // accent light (amber)
    const juce::Colour phosphor   { 0xffffcf7d };
    const juce::Colour crtBlack   { 0xff0f0904 };
    const juce::Colour crtGrid    { 0xff3d2811 };
    const juce::Colour ledOff     { 0xff2e2316 };
    const juce::Colour arcTrack   { 0xff111113 };
    const juce::Colour litText    { 0xff1c1207 };   // ink on a lit amber button
   #else
    constexpr bool flatFinish = true;    // flat matte panels with thin edges, no screws or bevels
    const juce::Colour edge       { 0xff31363b };
    const juce::Colour greenDim   { 0xff1d7a49 };
    // XAZA mastering finish (shared with XAZA Precision Clip): graphite, matte flat surfaces,
    // technological green as the only light
    constexpr bool darkFinish = true;
    const juce::Colour chassis    { 0xff1b1e21 };
    const juce::Colour panel      { 0xff24282c };
    const juce::Colour knob       { 0xff2a2f33 };
    const juce::Colour button     { 0xff24282c };
    const juce::Colour textDark   { 0xff8a939b };   // captions (dim)
    const juce::Colour textLight  { 0xffd9dee2 };
    const juce::Colour green      { 0xff2fd67b };
    const juce::Colour phosphor   { 0xff7fe7aa };   // traces and readouts
    const juce::Colour crtBlack   { 0xff15181b };   // display wells
    const juce::Colour crtGrid    { 0xff262b2f };
    const juce::Colour ledOff     { 0xff31363b };
    const juce::Colour arcTrack   { 0xff31363b };
    const juce::Colour litText    { 0xffd9dee2 };   // text on a lit (dim green) button
   #endif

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
/** Small display well for a numeric readout (flat graphite or recessed, by theme). */
void drawReadoutWell (juce::Graphics&, juce::Rectangle<float> area);
/** Frame around a display screen; the screen itself is filled with crtBlack. */
void drawDisplayFrame (juce::Graphics&, juce::Rectangle<float> frame, juce::Rectangle<float> screen, float corner);
/** Recessed screw head. */
void drawScrew (juce::Graphics&, juce::Point<float> centre, float radius, float angle = 0.6f);

/** Kept for compatibility: same as drawChassis with the XAZA brand. */
juce::Rectangle<int> drawHeader (juce::Graphics&, juce::Rectangle<int> bounds, const juce::String& title,
                                 const XalzaLookAndFeel* lnf = nullptr);
} // namespace xalza
