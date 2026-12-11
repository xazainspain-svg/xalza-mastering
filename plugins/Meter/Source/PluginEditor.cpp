#include "PluginEditor.h"

namespace
{
    struct Target { const char* name; float lufs; float tp; };
    constexpr std::array<Target, 5> targets { {
        { "Streaming (-14 LUFS / -1 dBTP)", -14.0f, -1.0f },
        { "Apple Music (-16 / -1)",         -16.0f, -1.0f },
        { "Club / loud (-9 / -0.3)",         -9.0f, -0.3f },
        { "Broadcast EBU R128 (-23 / -1)",  -23.0f, -1.0f },
        { "Podcast (-16 / -1)",             -16.0f, -1.0f },
    } };

    juce::String format (float v)
    {
        return v <= xalza::LoudnessMeter::silence + 1.0f ? juce::String ("--") : juce::String (v, 1);
    }
}

MeterEditor::MeterEditor (MeterProcessor& p) : AudioProcessorEditor (p), processor (p)
{
    setLookAndFeel (&lnf);
    readouts = { { { "Integrated", "LUFS", -100.0f }, { "Short-term", "LUFS", -100.0f },
                   { "Momentary", "LUFS", -100.0f }, { "Range", "LU", 0.0f },
                   { "True peak max", "dBTP", -100.0f } } };

    for (int i = 0; i < (int) targets.size(); ++i)
        targetBox.addItem (targets[(size_t) i].name, i + 1);
    targetBox.setSelectedId (1, juce::dontSendNotification);
    targetBox.onChange = [this] { repaint(); };
    resetButton.onClick = [this] { processor.requestReset(); };

    addAndMakeVisible (momentaryBar);
    addAndMakeVisible (shortTermBar);
    addAndMakeVisible (resetButton);
    addAndMakeVisible (targetBox);
    setSize (560, 340);
    startTimerHz (15);
}

MeterEditor::~MeterEditor()
{
    setLookAndFeel (nullptr);
}

void MeterEditor::paint (juce::Graphics& g)
{
    auto area = xalza::drawHeader (g, getLocalBounds(), "Loudness Meter", &lnf).reduced (16);
    area.removeFromLeft (90);              // bars
    area.removeFromBottom (40);            // controls

    const auto& t = targets[(size_t) juce::jmax (0, targetBox.getSelectedId() - 1)];
    const auto rowH = area.getHeight() / (int) readouts.size();

    for (size_t i = 0; i < readouts.size(); ++i)
    {
        auto row = area.removeFromTop (rowH).reduced (0, 3);
        g.setColour (xalza::colours::panel);
        g.fillRoundedRectangle (row.toFloat(), 4.0f);
        row = row.reduced (12, 0);

        const auto& r = readouts[i];
        auto colour = xalza::colours::text;
        if (i == 0 && r.value > xalza::LoudnessMeter::silence + 1.0f)
            colour = std::abs (r.value - t.lufs) <= 1.0f ? xalza::colours::good
                   : r.value > t.lufs ? xalza::colours::hot : xalza::colours::warn;
        if (i == 4 && r.value > t.tp)
            colour = xalza::colours::hot;

        g.setColour (xalza::colours::textDim);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (r.name.toUpperCase(), row, juce::Justification::centredLeft);
        g.setColour (colour);
        g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
        g.drawText (format (r.value) + " " + r.unit, row, juce::Justification::centredRight);
    }

    auto bars = getLocalBounds().withTrimmedTop (40).reduced (16).removeFromLeft (80);
    bars.removeFromBottom (40);
    g.setColour (xalza::colours::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("M", bars.removeFromBottom (14).removeFromLeft (40), juce::Justification::centred);
    g.drawText ("S", getLocalBounds().withTrimmedTop (40).reduced (16).removeFromLeft (80)
                         .withTrimmedBottom (40).removeFromBottom (14).withTrimmedLeft (40),
                juce::Justification::centred);
}

void MeterEditor::resized()
{
    auto area = getLocalBounds().withTrimmedTop (40).reduced (16);
    auto controls = area.removeFromBottom (40).withTrimmedTop (8);
    resetButton.setBounds (controls.removeFromRight (90));
    controls.removeFromRight (10);
    targetBox.setBounds (controls.withTrimmedLeft (90));

    auto bars = area.removeFromLeft (80).withTrimmedBottom (14);
    momentaryBar.setBounds (bars.removeFromLeft (40).reduced (8, 0));
    shortTermBar.setBounds (bars.reduced (8, 0));
}

void MeterEditor::timerCallback()
{
    readouts[0].value = processor.loudness.getIntegrated();
    readouts[1].value = processor.loudness.getShortTerm();
    readouts[2].value = processor.loudness.getMomentary();
    readouts[3].value = processor.loudness.getRange();
    readouts[4].value = processor.truePeak.getMaxDb();
    momentaryBar.setValue (readouts[2].value);
    shortTermBar.setValue (readouts[1].value);
    repaint();
}
