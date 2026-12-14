#include <JuceHeader.h>
using namespace xalza;

/** XAZA DYNEQ: 3 dynamic peak bands. Each band listens to its own band-pass (linked stereo) and
    moves its gain towards Range as the band exceeds Threshold (negative range = cut, positive = boost). */
class DynEqPlugin : public PluginBase
{
public:
    static constexpr int numBands = 3, coeffInterval = 16;
    int slicePhase = 0;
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
            l.add (choiceParam ("shape" + n, "Shape " + n, { "Bell", "Low shelf", "High shelf" }, 0));
            l.add (choiceParam ("route" + n, "Route " + n, EqEngine::routeNames(), 0));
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
        slicePhase = 0;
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
            const float hz = param ("f", b + 1), q = param ("q", b + 1), thr = param ("thr", b + 1), range = param ("range", b + 1);
            band.detector.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::bandPass, fs, hz, q, 0.0));
            const int route = choice ("route", b + 1), shape = choice ("shape", b + 1);
            const auto type = shape == 1 ? BiquadCoeffs::lowShelf : shape == 2 ? BiquadCoeffs::highShelf : BiquadCoeffs::peak;
            const bool ms = (route == EqEngine::mid || route == EqEngine::side) && ch > 1;
            auto uses = [&] (int c)
            {
                if (ch == 1 || route == EqEngine::stereo) return true;
                if (route == EqEngine::mid || route == EqEngine::left) return c == 0;
                return c == 1;
            };
            juce::dsp::AudioBlock<float> block (buffer);
            if (ms) midside::encode (block);

            // slices on a fixed 16-sample grid (slicePhase carries across calls): the detector runs over
            // the slice and the gain it reaches sets the filter for the next slice, so the result does
            // not depend on how the host splits its blocks
            for (int start = 0, phase = slicePhase; start < n;)
            {
                const int end = juce::jmin (n, start + coeffInterval - phase);
                for (int i = start; i < end; ++i)
                {
                    float x = 0.0f; int used = 0;
                    for (int c = 0; c < ch; ++c) if (uses (c)) { x += buffer.getSample (c, i); ++used; }
                    const float lvl = std::abs (band.detector.process (0, x / (float) juce::jmax (1, used)));
                    band.env = lvl > band.env ? atk * band.env + (1.0f - atk) * lvl : rel * band.env + (1.0f - rel) * lvl;
                }
                for (int c = 0; c < ch; ++c)
                {
                    if (! uses (c)) continue;
                    auto* d = buffer.getWritePointer (c);
                    for (int i = start; i < end; ++i) d[i] = band.filter.process (c, d[i]);
                }
                phase += end - start;
                start = end;
                if (phase == coeffInterval)
                {
                    phase = 0;
                    const float over = juce::Decibels::gainToDecibels (band.env, -120.0f) - thr;
                    band.gainDb = range * juce::jlimit (0.0f, 1.0f, over / 12.0f);
                    band.filter.setCoeffs (BiquadCoeffs::make (type, fs, hz, q, band.gainDb));
                }
            }
            if (ms) midside::decode (block);
            liveGain[(size_t) b] = band.gainDb;
            deepest = juce::jmin (deepest, band.gainDb);
        }
        slicePhase = (slicePhase + n) % coeffInterval;
        reportGainReduction (deepest);
        applyGainRamp (buffer, "output");
    }

    void addVisualHooks (VisualSources& s) override
    {
        s.eqResponseDb = [this] (float hz)
        {
            const auto sr = getSampleRate() > 0 ? getSampleRate() : 48000.0;
            double db = 0;
            for (int b = 0; b < numBands; ++b)
            {
                const int shape = choice ("shape", b + 1);
                const auto type = shape == 1 ? BiquadCoeffs::lowShelf : shape == 2 ? BiquadCoeffs::highShelf : BiquadCoeffs::peak;
                db += BiquadCoeffs::make (type, sr, param ("f", b + 1), param ("q", b + 1), liveGain[(size_t) b].load()).magnitudeDb (hz, sr);
            }
            return (float) db;
        };
        s.eqNodes = [this]
        {
            std::vector<EqNode> nodes;
            for (int b = 0; b < numBands; ++b)
                nodes.push_back ({ param ("f", b + 1), param ("range", b + 1), true });
            return nodes;
        };
        s.setEqNode = [this] (int i, float hz, float db)
        {
            for (auto [id, v] : { std::pair { "f", hz }, std::pair { "range", db } })
                if (auto* p = state.getParameter (id + juce::String (i + 1)))
                    p->setValueNotifyingHost (p->convertTo0to1 (v));
        };
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Harsh Tamer 2-5k", { { "f2", 3500.0f }, { "q2", 1.8f }, { "thr2", -28.0f }, { "range2", -5.0f } } },
            { "Boom Control", { { "f1", 110.0f }, { "q1", 1.2f }, { "thr1", -24.0f }, { "range1", -4.0f }, { "shape1", 0.0f } } },
            { "Sibilant Shelf", { { "f3", 7000.0f }, { "shape3", 2.0f }, { "thr3", -32.0f }, { "range3", -6.0f } } },
            { "Dynamic Air Lift", { { "f3", 12000.0f }, { "shape3", 2.0f }, { "thr3", -40.0f }, { "range3", 3.0f } } },
            { "Mid-only Body", { { "f1", 250.0f }, { "route1", 1.0f }, { "thr1", -26.0f }, { "range1", -3.0f }, { "q1", 1.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        EditorSpec s { "DynEQ", "Dynamic equaliser", {}, true, VisualEngine::equalizer };
        for (int b = 0; b < numBands; ++b)
        {
            const auto n = juce::String (b + 1);
            s.groups.push_back ({ "Band " + n, { "shape" + n, "route" + n, "f" + n, "q" + n, "thr" + n, "range" + n } });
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
