#pragma once

namespace xalza
{
/** The XAZA VISUAL ENGINE as a ready-made panel: mode selector (ART / MEASURE), the CRT in its
    bezel, the 13 visual controls, RANDOM, AUTO MORPH, FULL screen and POWER.
    Settings live in a ValueTree (a "VISUAL" child of the plugin state) so they are saved with the
    session but never appear as host automation. */
class VisualDeck : public juce::Component, private juce::Timer
{
public:
    explicit VisualDeck (juce::ValueTree visualState);
    ~VisualDeck() override;

    VisualEngine engine;

    /** Called when FULL is toggled; the editor should give the deck its whole area (or restore it). */
    std::function<void (bool)> onFullScreenChanged;
    bool isFullScreen() const noexcept { return full; }
    void setFullScreen (bool shouldBeFull);

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    /** Area of the CRT including its bezel (for the editor's own drawing). */
    juce::Rectangle<int> getScreenBounds() const noexcept { return bezel; }

private:
    void timerCallback() override;
    void showPage (bool artistic);
    void selectMode (int m);
    void pushSettingsToEngine();
    void loadFromState();

    juce::ValueTree tree;
    juce::OwnedArray<HardButton> modeButtons;
    HardButton artTab { "Art", true }, measureTab { "Measure", true };
    HardButton randomButton { "Random" }, morphButton { "Morph", true }, fullButton { "Full", true },
               powerButton { "Visual", true };
    juce::OwnedArray<juce::Slider> knobs;
    juce::Rectangle<int> bezel, knobArea, listArea;
    std::array<juce::Rectangle<int>, 3> groups;
    bool full = false, showingArt = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VisualDeck)
};
} // namespace xalza
