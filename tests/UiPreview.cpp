// Renders a mock-up of the shared UI to a PNG without opening a window:
//   UiPreview <out.png> [assets folder]
// With an assets folder, previews knob_base.png / knob_pointer.png / knob_filmstrip.png /
// panel_background.png before compiling them into the plugins.
#include <xalza_core/xalza_core.h>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    xalza::XalzaLookAndFeel lnf;
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
    static xalza::XalzaLookAndFeel* activeLnf = &lnf;

    if (argc > 2)
    {
        const juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
        auto load = [&] (const char* name) { return juce::ImageFileFormat::loadFrom (dir.getChildFile (name)); };
        if (auto strip = load ("knob_filmstrip.png"); strip.isValid())
            lnf.setKnobFilmstrip (strip, juce::jmax (strip.getWidth(), strip.getHeight()) / juce::jmin (strip.getWidth(), strip.getHeight()));
        lnf.setKnobLayers (load ("knob_base.png"), load ("knob_pointer.png"));
        lnf.setPanelBackground (load ("panel_background.png"));
    }

    struct Panel : juce::Component
    {
        juce::OwnedArray<juce::Slider> knobs;
        juce::StringArray names { "INPUT", "CEILING", "RELEASE", "CLIP", "AUTO RELEASE", "STEREO LINK" };
        xalza::LevelBar gr { -24.0f, 0.0f, true }, out { -48.0f, 0.0f };

        Panel()
        {
            const double values[] = { 0.45, 0.85, 0.3, 0.6, 0.5, 1.0 };  // normalised mock values
            const char* suffix[] = { " dB", " dBTP", " ms", " %", " %", " %" };
            for (int i = 0; i < 6; ++i)
            {
                auto* s = knobs.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow));
                s->setRange (0.0, 1.0);
                s->setNumDecimalPlacesToDisplay (1);
                s->setValue (values[i]);
                s->setTextValueSuffix (suffix[i]);
                s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
                addAndMakeVisible (s);
            }
            gr.setValue (-4.5f);
            out.setValue (-1.2f);
            addAndMakeVisible (gr);
            addAndMakeVisible (out);
            setSize (620, 420);
        }

        void paint (juce::Graphics& g) override
        {
            xalza::drawHeader (g, getLocalBounds(), "Limiter", activeLnf);
            g.setColour (xalza::colours::textDim);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            for (int i = 0; i < knobs.size(); ++i)
                g.drawText (names[i], knobs[i]->getBounds().withHeight (18).translated (0, -18), juce::Justification::centred);
        }

        void resized() override
        {
            auto area = getLocalBounds().withTrimmedTop (40);
            auto meters = area.removeFromRight (140).reduced (10);
            meters.removeFromBottom (36);
            gr.setBounds (meters.removeFromLeft (meters.getWidth() / 2).reduced (12, 4));
            out.setBounds (meters.reduced (12, 4));
            area = area.reduced (10).withTrimmedBottom (30);
            const auto w = area.getWidth() / 3;
            auto top = area.removeFromTop (area.getHeight() / 2);
            for (int i = 0; i < 6; ++i)
            {
                auto& row = i < 3 ? top : area;
                auto cell = i % 3 == 2 ? row : row.removeFromLeft (w);
                knobs[i]->setBounds (cell.withTrimmedTop (18));
            }
        }
    };

    Panel panel;
    const auto image = panel.createComponentSnapshot (panel.getLocalBounds(), true, 2.0f);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "ui_preview.png"));
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat().writeImageToStream (image, stream);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    return 0;
}
