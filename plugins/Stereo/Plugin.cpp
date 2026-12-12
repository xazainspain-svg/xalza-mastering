#include <JuceHeader.h>
using namespace xalza;

/** XAZA STEREO: 3-band M/S width (LR4 crossover, phase-coherent sum), mono bass and balance. */
class StereoPlugin : public PluginBase
{
public:
    StereoPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("split1", "Low split", 40.0f, 600.0f, 180.0f, "Hz", 0, 150.0f));
        l.add (floatParam ("split2", "High split", 1000.0f, 12000.0f, 4000.0f, "Hz", 0, 4000.0f));
        l.add (floatParam ("wLow", "Low width", 0.0f, 200.0f, 100.0f, "%", 0));
        l.add (floatParam ("wMid", "Mid width", 0.0f, 200.0f, 100.0f, "%", 0));
        l.add (floatParam ("wHigh", "High width", 0.0f, 200.0f, 100.0f, "%", 0));
        l.add (boolParam ("monoBass", "Mono bass", false));
        l.add (floatParam ("balance", "Balance", -100.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        xover.prepare ({ sr, (juce::uint32) block, (juce::uint32) ch }, 3);
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples();
        if (buffer.getNumChannels() < 2) return;
        xover.setFrequency (0, param ("split1"));
        xover.setFrequency (1, juce::jmax (param ("split2"), param ("split1") * 2.0f));
        xover.process (buffer);
        const float widths[] = { flag ("monoBass") ? 0.0f : param ("wLow") * 0.01f, param ("wMid") * 0.01f, param ("wHigh") * 0.01f };
        for (int b = 0; b < 3; ++b)
        {
            auto& band = xover.getBand (b);
            auto* l = band.getWritePointer (0);
            auto* r = band.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]) * widths[b];
                l[i] = m + s; r[i] = m - s;
            }
        }
        xover.sum (buffer, n);
        const float bal = param ("balance") * 0.01f, out = juce::Decibels::decibelsToGain (param ("output"));
        buffer.applyGain (0, 0, n, out * juce::jmin (1.0f, 1.0f - bal));
        buffer.applyGain (1, 0, n, out * juce::jmin (1.0f, 1.0f + bal));
    }

    EditorSpec editorSpec() const override
    {
        return { "Stereo", "Multiband stereo imager",
                 { { "Crossover", { "split1", "split2" } },
                   { "Width", { "wLow", "wMid", "wHigh", "monoBass" } },
                   { "Output", { "balance", "output" } } },
                 false, VisualEngine::vectorscope };
    }

private:
    Crossover xover;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StereoPlugin(); }
