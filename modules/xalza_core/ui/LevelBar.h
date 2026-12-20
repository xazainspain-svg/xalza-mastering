#pragma once

namespace xalza
{
/** Recessed vertical LED bar, monochrome green. Set the value (dB) from a timer.
    With inverted = true it grows downwards (gain reduction). */
class LevelBar : public juce::Component
{
public:
    LevelBar (float minDbIn, float maxDbIn, bool invertedIn = false)
        : minDb (minDbIn), maxDb (maxDbIn), value (invertedIn ? maxDbIn : -100.0f), inverted (invertedIn) {}

    void setValue (float db)
    {
        if (std::abs (db - value) > 0.01f) { value = db; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        if (colours::flatFinish)
        {
            g.setColour (colours::crtBlack);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (colours::edge);
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 3.0f);
            g.setColour (colours::crtBlack);
            g.fillRoundedRectangle (r, 3.0f);
        }
        r = r.reduced (3.0f);

        const auto norm = juce::jlimit (0.0f, 1.0f, (value - minDb) / (maxDb - minDb));
        const auto amount = inverted ? 1.0f - norm : norm;
        const auto segH = 4.0f;
        const auto numSeg = (int) (r.getHeight() / segH);
        const auto litSeg = (int) std::round (amount * (float) numSeg);

        for (int i = 0; i < numSeg; ++i)
        {
            const auto idx = inverted ? i : numSeg - 1 - i;     // index from where it grows
            const auto lit = idx < litSeg;
            const auto seg = juce::Rectangle<float> (r.getX(), r.getY() + (float) i * segH, r.getWidth(), segH - 1.0f);
            const auto top = ! inverted && idx >= (int) (numSeg * 0.92f);   // last 8 %: brighter phosphor
            g.setColour (lit ? (top ? colours::phosphor : colours::green) : colours::crtGrid.withAlpha (0.6f));
            g.fillRect (seg);
        }
    }

private:
    float minDb, maxDb, value;
    bool inverted;
};
} // namespace xalza
