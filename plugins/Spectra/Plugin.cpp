#include <JuceHeader.h>
using namespace xalza;

/** XAZA SPECTRA: dynamic resonance suppressor + spectral compressor (STFT).
    Narrow peaks are cut against a log-frequency envelope of the same frame; Compress pulls
    bins that rise above their own slow average. Live gain curve on the CRT. */
class SpectraPlugin : public SpectralPluginBase
{
public:
    SpectraPlugin() : SpectralPluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("depth", "Depth", 0.0f, 100.0f, 50.0f, "%", 0));
        l.add (floatParam ("sharpness", "Sharpness", 0.0f, 100.0f, 50.0f, "%", 0));
        l.add (floatParam ("selectivity", "Selectivity", 0.0f, 100.0f, 50.0f, "%", 0));
        l.add (floatParam ("compress", "Compress", 0.0f, 100.0f, 0.0f, "%", 0));
        addTimes (l, 5.0f, 80.0f);
        addFocus (l);
        l.add (floatParam ("tilt", "Tilt", -100.0f, 100.0f, 0.0f, "%", 0));
        addMode (l);
        addOutput (l);
        return l;
    }

    void configure (SpectralShaper::Settings& s) override
    {
        s.depth = param ("depth") * 0.01f;
        s.sharpness = param ("sharpness") * 0.01f;
        s.selectivity = param ("selectivity") * 0.01f;
        s.compress = param ("compress") * 0.01f;
        s.tilt = param ("tilt") * 0.01f;
        readTimes (s);
        readFocus (s);
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Resonance Tamer", { { "depth", 40.0f }, { "sharpness", 60.0f }, { "selectivity", 60.0f } } },
            { "Harshness Control", { { "depth", 50.0f }, { "sharpness", 40.0f }, { "tilt", 40.0f } } },
            { "Low-Mid Clean", { { "depth", 45.0f }, { "tilt", -50.0f } } },
            { "Spectral Compress", { { "depth", 30.0f }, { "compress", 50.0f } } },
            { "Gentle Master", { { "depth", 20.0f }, { "sharpness", 50.0f }, { "selectivity", 40.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Spectra", "Resonance suppressor",
                 { { "Resonances", { "depth", "sharpness", "selectivity", "compress" } },
                   { "Timing", { "attack", "release" } },
                   { "Focus", { "lowHz", "highHz", "tilt", "mode" } },
                   { "Output", { "delta", "mix", "output", "latency" } } },
                 true, VisualEngine::equalizer };
    }
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SpectraPlugin(); }
