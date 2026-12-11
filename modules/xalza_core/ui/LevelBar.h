#pragma once

namespace xalza
{
/** Vertical bar meter. Set the value (dB) from a timer; draws from minDb to maxDb.
    With inverted = true it grows downwards (for gain reduction). */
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
        // recessed well
        g.setColour (juce::Colour (0xff0b0c0f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.6f), r.getTopLeft(),
                                                 juce::Colours::transparentBlack, r.getTopLeft().translated (0, 8), false));
        g.fillRoundedRectangle (r, 4.0f);
        r = r.reduced (3.0f);

        const auto norm = juce::jlimit (0.0f, 1.0f, (value - minDb) / (maxDb - minDb));
        juce::Rectangle<float> fill;
        if (inverted)
        {
            fill = r.withHeight (r.getHeight() * (1.0f - norm));
            g.setGradientFill (juce::ColourGradient (colours::accent, fill.getTopLeft(),
                                                     colours::accent.darker (0.6f), r.getBottomLeft(), false));
        }
        else
        {
            fill = r.withTrimmedTop (r.getHeight() * (1.0f - norm));
            juce::ColourGradient grad (colours::good, r.getBottomLeft(), colours::hot, r.getTopLeft(), false);
            grad.addColour (0.75, colours::warn);   // scale position of the -12 dB zone
            g.setGradientFill (grad);
        }
        g.fillRoundedRectangle (fill, 2.0f);

        // LED segments
        g.setColour (juce::Colour (0xff0b0c0f).withAlpha (0.8f));
        for (auto y = r.getY() + 4.0f; y < r.getBottom(); y += 4.0f)
            g.fillRect (r.getX(), y, r.getWidth(), 1.0f);

        // glass reflection
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.12f), r.getTopLeft(),
                                                 juce::Colours::transparentWhite, r.getTopRight(), false));
        g.fillRect (r.withWidth (r.getWidth() * 0.4f));
    }

private:
    float minDb, maxDb, value;
    bool inverted;
};
} // namespace xalza
