#pragma once

namespace xalza
{
namespace colours
{
    const juce::Colour background { 0xff121418 };
    const juce::Colour panel      { 0xff1c1f26 };
    const juce::Colour track      { 0xff2a2f3a };
    const juce::Colour accent     { 0xffff8a3d };
    const juce::Colour text       { 0xffe6e8ee };
    const juce::Colour textDim    { 0xff8a90a0 };
    const juce::Colour good       { 0xff4cd17b };
    const juce::Colour warn       { 0xffffc443 };
    const juce::Colour hot        { 0xffff4d4d };
}

/** Shared look & feel for every plugin in the collection. */
class XalzaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    XalzaLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;

    /** Use a pre-rendered knob instead of the procedural one (e.g. made in Blender or with an AI
        image tool). The image is a vertical or horizontal strip of numFrames square frames,
        frame 0 = minimum. Pass an invalid image to go back to the procedural knob. */
    void setKnobFilmstrip (juce::Image strip, int numFrames);

    /** Two-layer knob: a static base (lighting stays fixed) and a pointer layer of the same size,
        drawn pointing straight up (12 o'clock) and rotated with the value. Either may be invalid. */
    void setKnobLayers (juce::Image base, juce::Image pointer);

    /** Optional image drawn behind the whole plugin UI (scaled to fill). */
    void setPanelBackground (juce::Image image)   { panelBackground = image; }
    const juce::Image& getPanelBackground() const { return panelBackground; }

private:
    void drawProceduralKnob (juce::Graphics&, juce::Rectangle<float> bounds, float pos,
                             float startAngle, float endAngle, bool hover, bool drawCap);

    juce::Image filmstrip, knobBase, knobPointer, panelBackground;
    int filmstripFrames = 0;
};

/** Rotary knob with a name label underneath and the value inside a text box. */
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& name);
    void resized() override;

private:
    juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Label label;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

/** Draws the plugin title bar. Call from paint(). Returns the remaining area. */
class XalzaLookAndFeel;
juce::Rectangle<int> drawHeader (juce::Graphics&, juce::Rectangle<int> bounds, const juce::String& title,
                                 const XalzaLookAndFeel* lnf = nullptr);
} // namespace xalza
