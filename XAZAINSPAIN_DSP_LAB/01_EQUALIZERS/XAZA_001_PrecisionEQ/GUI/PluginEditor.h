// XAZA PRECISION EQ - editor. XAZAINSPAIN visual identity: graphite, matte surfaces, technological green.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"

namespace xazaui
{
    const juce::Colour background { 0xff1b1e21 }, panel { 0xff24282c }, panelEdge { 0xff31363b },
                       text { 0xffd9dee2 }, dim { 0xff8a939b }, green { 0xff2fd67b }, greenDim { 0xff1d7a49 }, warn { 0xffe0b341 };

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    };

    juce::Colour bandColour (int band);
}

/** Frequency-response display: analyser, total curve (exact digital response), draggable band nodes. */
class EqGraph : public juce::Component
{
public:
    EqGraph (PrecisionEqProcessor&, std::function<void (int)> onSelect);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    void setSelected (int b) { selected = b; repaint(); }
    void setSpectrum (const std::vector<float>& db) { spectrum = db; }
    bool isDraggingNode() const { return dragging >= 0; }
    bool showAnalyser = true;

    static constexpr double fLo = 20.0, fHi = 20000.0, dbRange = 18.0;

private:
    float xForFreq (double f) const;
    double freqForX (float x) const;
    float yForDb (double db) const;
    double dbForY (float y) const;
    juce::Point<float> nodePosition (int band, const xaza::eq::Params&) const;
    xaza::eq::Params liveParams() const;   // parameters with tracked bands at the frequency they run at
    int hitNode (juce::Point<float>) const;
    void setParam (int band, const char* field, float value);
    void createBand (juce::Point<float>);
    void deleteBand (int band);
    void showBandMenu (int band);

    PrecisionEqProcessor& proc;
    std::function<void (int)> onSelect;
    int selected = 0, dragging = -1, hover = -1;
    juce::Point<float> dragStart;
    double dragFreq0 = 1000.0, dragGain0 = 0.0;
    std::vector<float> spectrum;
};

/** Floating editor of the selected band (drawn next to its node). */
class BandPanel : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    // the panel can be moved by dragging its background; it then stays where it was left
    void mouseDown (const juce::MouseEvent& e) override { dragger.startDraggingComponent (this, e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        juce::ComponentBoundsConstrainer c;
        c.setMinimumOnscreenAmounts (getHeight(), getWidth(), getHeight(), getWidth());
        dragger.dragComponent (this, e, &c);
    }
    int band = 0;
    juce::String title;
private:
    juce::ComponentDragger dragger;
};

class PrecisionEqEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PrecisionEqEditor (PrecisionEqProcessor&);
    ~PrecisionEqEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void selectBand (int b);   // -1 = none (the band panel closes)
    void layoutPanel (bool followNode = true);   // false: keep the panel where it is (only resize/refill it)
    void updateAnalyser();
    void setMode (int m);      // 0 static, 1 dynamic, 2 resonance (writes dyn / reso of the selected band)
    void addSmoothBand();

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    void setupKnob (Knob&, const char* name, juce::Component& parent, int textW = 62);

    PrecisionEqProcessor& proc;
    xazaui::LookAndFeel lnf;
    juce::Component content;   // laid out at the design size, scaled as a whole
    juce::TooltipWindow tooltips { this, 500 };
    EqGraph graph;
    BandPanel panel;
    juce::ToggleButton bandOn { "ON" }, bandTrack { "TRACK PITCH" }, autoGain { "AUTO GAIN" }, analyser { "ANALYSER" }, delta { "DELTA" };
    juce::TextButton modeStatic { "STATIC" }, modeDyn { "DYNAMIC" }, modeReso { "RESONANCE" }, closeBand { "X" }, deleteBand { "DELETE" }, smooth { "+ SMOOTH" };
    juce::ComboBox type, slope, route, presets;
    Knob freq, gain, q, thresh, ratio, attack, release, range, sens, width, harm;     // selected band (in the panel)
    Knob rDepth, rSharp, rSelect, rSpeed, mix, output;                               // global bar
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt, trackAtt, autoAtt, deltaAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt, slopeAtt, routeAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> globalAtts;
    int selected = -1, shownMode = -1, shownLatency = -1;
    float inPeak = -120.0f, outPeak = -120.0f;

    // analyser
    static constexpr int fftOrder = 13, fftSize = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    std::vector<float> ring = std::vector<float> ((size_t) fftSize, 0.0f), fftData = std::vector<float> ((size_t) fftSize * 2, 0.0f), window;
    int ringPos = 0;
    std::vector<float> smoothedDb;

    juce::Rectangle<int> graphArea, barArea, resoArea, meterArea;
    static constexpr int designW = 1180, designH = 640;
};
