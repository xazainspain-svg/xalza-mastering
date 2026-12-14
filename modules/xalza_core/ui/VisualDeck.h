#pragma once

namespace xalza
{
/** The XAZA VISUAL ENGINE as a ready-made panel: mode selector (ART / MEASURE), the CRT in its
    bezel and a menu button (three bars) that opens the drawer with the 13 visual controls, RANDOM,
    AUTO MORPH, FULL screen and POWER. The drawer is closed by default so the screen gets the room.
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
    /** Opens or closes the drawer with the visual controls (remembered in the state). */
    void setMenuOpen (bool shouldBeOpen);
    bool isMenuOpen() const noexcept { return menuOpen; }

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
    void updateVisibility();

    /** Three-bar menu toggle drawn in the chassis style. */
    struct MenuButton : juce::Button
    {
        MenuButton() : juce::Button ("Visual controls") { setClickingTogglesState (true); setTooltip ("Visual controls"); }
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    };

    juce::ValueTree tree;
    juce::OwnedArray<HardButton> modeButtons;
    HardButton artTab { "Art", true }, measureTab { "Measure", true };
    HardButton randomButton { "Random" }, morphButton { "Morph", true }, fullButton { "Full", true },
               powerButton { "Visual", true };
    MenuButton menuButton;
    juce::OwnedArray<juce::Slider> knobs;
    juce::Rectangle<int> bezel, knobArea, listArea;
    std::array<juce::Rectangle<int>, 3> groups;
    bool full = false, showingArt = true, menuOpen = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VisualDeck)
};
} // namespace xalza
