#include "PluginEditor.h"

namespace
{
    struct Target { const char* name; float lufs; float tp; };
    constexpr std::array<Target, 5> targets { {
        { "Streaming -14 / -1",  -14.0f, -1.0f },
        { "Apple Music -16 / -1", -16.0f, -1.0f },
        { "Club -9 / -0.3",       -9.0f, -0.3f },
        { "EBU R128 -23 / -1",   -23.0f, -1.0f },
        { "Podcast -16 / -1",    -16.0f, -1.0f },
    } };

    juce::String format (float v, const char* unit)
    {
        return v <= xalza::LoudnessMeter::silence + 1.0f ? juce::String ("--") : juce::String (v, 1) + unit;
    }
}

MeterEditor::MeterEditor (MeterProcessor& p)
    : AudioProcessorEditor (p), processor (p), deck (p.visualState)
{
    setLookAndFeel (&lnf);
    deck.engine.setSources ({ &p.tap, nullptr, [this]
    {
        xalza::MeterSnapshot m;
        m.lufsM = processor.loudness.getMomentary();
        m.lufsS = processor.loudness.getShortTerm();
        m.lufsI = processor.loudness.getIntegrated();
        m.lra = processor.loudness.getRange();
        m.truePeakDb = processor.truePeak.getCurrentDb();
        m.truePeakMaxDb = processor.truePeak.getMaxDb();
        m.ceilingDb = targets[(size_t) juce::jmax (0, targetBox.getSelectedId() - 1)].tp;
        return m;
    } });
    deck.onFullScreenChanged = [this] (bool) { resized(); repaint(); };

    for (int i = 0; i < (int) targets.size(); ++i)
        targetBox.addItem (targets[(size_t) i].name, i + 1);
    targetBox.setSelectedId ((int) processor.visualState.getProperty ("target", 1), juce::dontSendNotification);
    targetBox.onChange = [this] { processor.visualState.setProperty ("target", targetBox.getSelectedId(), nullptr); repaint(); };
    resetButton.onClick = [this] { processor.requestReset(); };

    for (auto* c : std::initializer_list<juce::Component*> { &deck, &resetButton, &targetBox, &momentaryBar, &shortTermBar })
        addAndMakeVisible (c);
    addAndMakeVisible (licenseBanner);
    licenseBanner.onLayoutChange = [this] { resized(); };
    setSize (1240, 720);
    startTimerHz (15);
}

MeterEditor::~MeterEditor()
{
    setLookAndFeel (nullptr);
}

void MeterEditor::paint (juce::Graphics& g)
{
    if (deck.isFullScreen())
    {
        g.fillAll (xalza::colours::crtBlack);
        return;
    }
    xalza::drawChassis (g, getLocalBounds(), "Scope", "Loudness & visual analyser  /  Mastering Engine MX-2026");
    xalza::drawInsetPanel (g, column.toFloat());

    const auto& t = targets[(size_t) juce::jmax (0, targetBox.getSelectedId() - 1)];
    auto c = column.reduced (12);
    xalza::drawEngravedText (g, "Loudness", c.removeFromTop (20).toFloat(), juce::Justification::centred, 12.0f, true);
    c.removeFromTop (230);   // bars

    struct Row { const char* caption; float value; const char* unit; int kind; };
    const Row rows[] = { { "Integrated", processor.loudness.getIntegrated(), " LUFS", 1 },
                         { "Short-term", processor.loudness.getShortTerm(), " LUFS", 0 },
                         { "Momentary", processor.loudness.getMomentary(), " LUFS", 0 },
                         { "Range", processor.loudness.getRange(), " LU", 0 },
                         { "True peak max", processor.truePeak.getMaxDb(), " dBTP", 2 } };
    for (const auto& r : rows)
    {
        auto row = c.removeFromTop (54);
        xalza::drawEngravedText (g, r.caption, row.removeFromTop (16).toFloat(), juce::Justification::centredLeft, 10.0f, true);
        auto d = row.reduced (0, 3).toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (d, 4.0f);
        g.setColour (xalza::colours::crtBlack);
        g.fillRoundedRectangle (d.reduced (2.0f), 3.0f);
        // monochrome rule: state shown by brightness / a marker, never by other hues
        auto colour = xalza::colours::green;
        juce::String mark;
        if (r.kind == 1 && r.value > xalza::LoudnessMeter::silence + 1.0f)
        {
            colour = std::abs (r.value - t.lufs) <= 1.0f ? xalza::colours::phosphor : xalza::colours::green.withAlpha (0.7f);
            mark = std::abs (r.value - t.lufs) <= 1.0f ? "OK " : r.value > t.lufs ? "HI " : "LO ";
        }
        if (r.kind == 2 && r.value > t.tp)
        {
            colour = xalza::colours::phosphor;
            mark = "OVER ";
        }
        g.setColour (colour);
        g.setFont (xalza::fonts::mono (20.0f));
        g.drawText (format (r.value, r.unit), d.reduced (10.0f, 0.0f), juce::Justification::centredRight);
        g.setFont (xalza::fonts::mono (11.0f));
        g.drawText (mark, d.reduced (10.0f, 0.0f), juce::Justification::centredLeft);
    }
    xalza::drawEngravedText (g, "Target", c.removeFromTop (18).toFloat(), juce::Justification::centredLeft, 10.0f, true);
}

void MeterEditor::resized()
{
    if (deck.isFullScreen())
    {
        for (auto* ch : getChildren())
            ch->setVisible (ch == &deck);
        deck.setBounds (getLocalBounds());
        return;
    }
    for (auto* ch : getChildren())
        ch->setVisible (true);
    licenseBanner.setVisible (licenseBanner.preferredHeight() > 0);
    licenseBanner.setBounds ((getWidth() - 340) / 2, 13, 340, 22);   // header centre, clear of title and subtitle

    auto area = getLocalBounds().reduced (28, 8).withTrimmedTop (48).withTrimmedBottom (14);
    column = area.removeFromRight (250);
    area.removeFromRight (8);
    deck.setBounds (area);

    auto c = column.reduced (12).withTrimmedTop (24);
    auto bars = c.removeFromTop (220);
    momentaryBar.setBounds (bars.removeFromLeft (bars.getWidth() / 2).reduced (30, 0));
    shortTermBar.setBounds (bars.reduced (30, 0));
    c.removeFromTop (10 + 5 * 54 + 18);
    targetBox.setBounds (c.removeFromTop (28));
    c.removeFromTop (10);
    resetButton.setBounds (c.removeFromTop (32));
}

void MeterEditor::timerCallback()
{
    momentaryBar.setValue (processor.loudness.getMomentary());
    shortTermBar.setValue (processor.loudness.getShortTerm());
    if (! deck.isFullScreen())
        repaint (column);
}
