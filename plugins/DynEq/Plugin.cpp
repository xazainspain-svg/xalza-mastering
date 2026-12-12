#include <JuceHeader.h>
using namespace xalza;

/** XAZA DYNEQ: 3 dynamic peak bands. Each band listens to its own band-pass (linked stereo) and
    moves its gain towards Range as the band exceeds Threshold (negative range = cut, positive = boost). */
class DynEqPlugin : public PluginBase
{
public:
    static constexpr int numBands = 3, coeffInterval = 16;
    DynEqPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        const float freqs[] = { 150.0f, 2500.0f, 7000.0f };
        for (int b = 0; b < numBands; ++b)
        {
            const auto n = juce::String (b + 1);
            l.add (floatParam ("f" + n, "Freq " + n, 20.0f, 20000.0f, freqs[b], "Hz", 0, 1000.0f));
            l.add (floatParam ("q" + n, "Q " + n, 0.3f, 8.0f, 1.5f, "", 2, 1.5f));
            l.add (floatParam ("thr" + n, "Threshold " + n, -60.0f, 0.0f, -30.0f, "dB", 1));
            l.add (floatParam ("range" + n, "Range " + n, -18.0f, 18.0f, -6.0f, "dB", 1));
        }
        l.add (floatParam ("attack", "Attack", 0.5f, 100.0f, 5.0f, "ms", 1, 10.0f));
        l.add (floatParam ("release", "Release", 10.0f, 1000.0f, 120.0f, "ms", 0, 150.0f));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int, int) override
    {
        fs = sr;
        for (auto& b : bands) { b.detector.reset(); b.filter.reset(); b.env = 0.0f; b.gainDb = 0.0f; }
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples(), ch = juce::jmin (buffer.getNumChannels(), Biquad::maxChannels);
        const float atk = std::exp (-1.0f / (0.001f * param ("attack") * (float) fs));
        const float rel = std::exp (-1.0f / (0.001f * param ("release") * (float) fs));
        float deepest = 0.0f;

        for (int b = 0; b < numBands; ++b)
        {
            auto& band = bands[(size_t) b];
            const auto id = juce::String (b + 1);
            const float hz = param ("f" + id), q = param ("q" + id), thr = param ("thr" + id), range = param ("range" + id);
            band.detector.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::bandPass, fs, hz, q, 0.0));

            for (int start = 0; start < n; start += coeffInterval)
            {
                const int end = juce::jmin (n, start + coeffInterval);
                // detector runs ahead over this slice, then the filter uses the resulting gain
                for (int i = start; i < end; ++i)
                {
                    float x = 0.0f;
                    for (int c = 0; c < ch; ++c) x += buffer.getSample (c, i);
                    const float lvl = std::abs (band.detector.process (0, x / (float) ch));
                    band.env = lvl > band.env ? atk * band.env + (1.0f - atk) * lvl : rel * band.env + (1.0f - rel) * lvl;
                }
                const float over = juce::Decibels::gainToDecibels (band.env, -120.0f) - thr;
                band.gainDb = range * juce::jlimit (0.0f, 1.0f, over / 12.0f);
                band.filter.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::peak, fs, hz, q, band.gainDb));
                for (int c = 0; c < ch; ++c)
                {
                    auto* d = buffer.getWritePointer (c);
                    for (int i = start; i < end; ++i) d[i] = band.filter.process (c, d[i]);
                }
            }
            liveGain[(size_t) b] = band.gainDb;
            deepest = juce::jmin (deepest, band.gainDb);
        }
        reportGainReduction (deepest);
        buffer.applyGain (juce::Decibels::decibelsToGain (param ("output")));
    }

    void addVisualHooks (VisualSources& s) override
    {
        s.eqResponseDb = [this] (float hz)
        {
            const auto sr = getSampleRate() > 0 ? getSampleRate() : 48000.0;
            double db = 0;
            for (int b = 0; b < numBands; ++b)
            {
                const auto id = juce::String (b + 1);
                db += BiquadCoeffs::make (BiquadCoeffs::peak, sr, param ("f" + id), param ("q" + id),
                                          liveGain[(size_t) b].load()).magnitudeDb (hz, sr);
            }
            return (float) db;
        };
        s.eqNodes = [this]
        {
            std::vector<EqNode> nodes;
            for (int b = 0; b < numBands; ++b)
                nodes.push_back ({ param ("f" + juce::String (b + 1)), param ("range" + juce::String (b + 1)), true });
            return nodes;
        };
        s.setEqNode = [this] (int i, float hz, float db)
        {
            for (auto [id, v] : { std::pair { "f", hz }, std::pair { "range", db } })
                if (auto* p = state.getParameter (id + juce::String (i + 1)))
                    p->setValueNotifyingHost (p->convertTo0to1 (v));
        };
    }

    EditorSpec editorSpec() const override
    {
        EditorSpec s { "DynEQ", "Dynamic equaliser", {}, true, VisualEngine::equalizer };
        for (int b = 0; b < numBands; ++b)
        {
            const auto n = juce::String (b + 1);
            s.groups.push_back ({ "Band " + n, { "f" + n, "q" + n, "thr" + n, "range" + n } });
        }
        s.groups.push_back ({ "Global", { "attack", "release", "output" } });
        return s;
    }

private:
    struct Band { Biquad detector, filter; float env = 0.0f, gainDb = 0.0f; };
    double fs = 48000.0;
    std::array<Band, numBands> bands;
    std::array<std::atomic<float>, numBands> liveGain {};
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DynEqPlugin(); }
