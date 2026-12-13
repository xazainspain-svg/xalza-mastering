#include <JuceHeader.h>
using namespace xalza;

/** XAZA EQ: 8-band mastering EQ.
    Per band: on, shape (bell, shelves, cuts 6-48 dB/oct, notch, band pass, tilt), slope, freq, gain, Q,
    and routing (stereo, mid, side, left, right). Global phase mode: zero latency, natural (4x), linear phase. */
class EqPlugin : public PluginBase
{
public:
    static constexpr int numBands = EqEngine::maxBands;
    EqPlugin() : PluginBase (layout()) {}

    static juce::String id (const char* p, int b) { return juce::String (p) + juce::String (b + 1); }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        const float freqs[] = { 30, 80, 250, 700, 2000, 5000, 10000, 18000 };
        const int shapes[] = { EqEngine::lowCut, EqEngine::lowShelf, EqEngine::bell, EqEngine::bell,
                               EqEngine::bell, EqEngine::bell, EqEngine::highShelf, EqEngine::highCut };
        for (int b = 0; b < numBands; ++b)
        {
            const auto n = juce::String (b + 1);
            l.add (boolParam (id ("on", b), "On " + n, b >= 1 && b <= 6));
            l.add (choiceParam (id ("shape", b), "Shape " + n, EqEngine::shapeNames(), shapes[b]));
            l.add (choiceParam (id ("slope", b), "Slope " + n, EqEngine::slopeNames(), 2));
            l.add (floatParam (id ("f", b), "Freq " + n, 10.0f, 22000.0f, freqs[b], "Hz", 0, 1000.0f));
            l.add (floatParam (id ("g", b), "Gain " + n, -18.0f, 18.0f, 0.0f, "dB", 1));
            l.add (floatParam (id ("q", b), "Q " + n, 0.1f, 18.0f, 0.71f, "", 2, 1.0f));
            l.add (choiceParam (id ("route", b), "Route " + n, EqEngine::routeNames(), 0));
        }
        l.add (choiceParam ("phase", "Phase", EqEngine::phaseNames(), 0));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    EqEngine::Bands bands() const
    {
        EqEngine::Bands out;
        for (int b = 0; b < numBands; ++b)
        {
            auto& x = out[(size_t) b];
            x.on = flag ("on", b + 1);
            x.shape = choice ("shape", b + 1);
            x.slope = choice ("slope", b + 1);
            x.hz = param ("f", b + 1);
            x.gainDb = param ("g", b + 1);
            x.q = param ("q", b + 1);
            x.route = choice ("route", b + 1);
        }
        return out;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        engine.prepare (sr, block, ch);
        engine.setPhase (choice ("phase"));
        lastPhase = choice ("phase");
        setLatencySamples (engine.getLatencySamples());
        outGain.reset (sr, 0.05);
        outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (param ("output")));
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        if (choice ("phase") != lastPhase)
        {
            lastPhase = choice ("phase");
            engine.setPhase (lastPhase);
            setLatencySamples (engine.getLatencySamples());
        }
        engine.process (buffer, bands());
        outGain.setTargetValue (juce::Decibels::decibelsToGain (param ("output")));
        outGain.applyGain (buffer, buffer.getNumSamples());
    }

    // deterministic auto gain: the EQ curve's loudness change on pink, K-weighted programme
    bool staticAutoGainDb (float& db) override
    {
        const auto b = bands();
        const bool analog = choice ("phase") != EqEngine::zeroLatency;
        if (! agValid || ! (b == agBands) || analog != agAnalog)
        {
            agBands = b; agAnalog = analog; agValid = true;
            agDb = (float) -EqEngine::loudnessChangeDb (b, getSampleRate() > 0 ? getSampleRate() : 48000.0, analog);
        }
        db = agDb;
        return true;
    }

    void addVisualHooks (VisualSources& s) override
    {
        s.eqResponseDb = [this] (float hz)
        {
            const auto sr = getSampleRate() > 0 ? getSampleRate() : 48000.0;
            // the curve shown is the real response, auto gain offset included
            const auto ag = flag ("autoGain") ? getAutoGainDb() : 0.0f;
            return (float) EqEngine::totalDb (bands(), hz, sr, choice ("phase") != EqEngine::zeroLatency) + ag + param ("output");
        };
        s.eqNodes = [this]
        {
            std::vector<EqNode> nodes;
            for (int b = 0; b < numBands; ++b)
                nodes.push_back ({ param ("f", b + 1), param ("g", b + 1), flag ("on", b + 1) });
            return nodes;
        };
        s.setEqNode = [this] (int i, float hz, float db)
        {
            for (auto [p, v] : { std::pair { "f", hz }, std::pair { "g", db } })
                if (auto* prm = state.getParameter (id (p, i)))
                    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        };
    }

    std::unique_ptr<juce::Component> createExtraPanel (juce::String& name, int& weight) override
    {
        name = "Bands";
        weight = 8;
        return std::make_unique<BandPanel> (state, numBands,
            [] (int b) { return juce::StringArray { id ("on", b), id ("shape", b), id ("slope", b), id ("route", b),
                                                     id ("f", b), id ("g", b), id ("q", b) }; },
            [] (int b) { return id ("on", b); });
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Master - Gentle Air", { { "on1", 1.0f }, { "f1", 25.0f }, { "g2", 0.0f }, { "g7", 1.5f }, { "f7", 12000.0f }, { "q7", 0.6f } } },
            { "Master - Low-End Tighten", { { "on1", 1.0f }, { "f1", 30.0f }, { "g2", -1.5f }, { "f2", 60.0f }, { "g3", -1.0f }, { "f3", 220.0f }, { "q3", 1.2f } } },
            { "Mud Cleanup", { { "g3", -2.5f }, { "f3", 300.0f }, { "q3", 1.4f }, { "g4", -1.0f }, { "f4", 550.0f }, { "q4", 2.0f } } },
            { "Vocal Presence", { { "g5", 2.0f }, { "f5", 3000.0f }, { "q5", 1.0f }, { "g7", 1.0f }, { "f7", 10000.0f } } },
            { "Side Air / Mid Focus", { { "g7", 2.0f }, { "f7", 9000.0f }, { "route7", 2.0f }, { "g2", 1.0f }, { "f2", 90.0f }, { "route2", 1.0f } } },
            { "Linear Phase Polish", { { "phase", 2.0f }, { "on1", 1.0f }, { "f1", 20.0f }, { "g2", 0.8f }, { "g7", 1.2f }, { "f7", 14000.0f } } },
            { "Analog Smile", { { "phase", 1.0f }, { "g2", 2.0f }, { "f2", 70.0f }, { "g4", -1.0f }, { "f4", 800.0f }, { "q4", 0.7f }, { "g7", 2.0f }, { "f7", 11000.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "EQ", "8-band mastering equaliser", { { "Global", { "phase", "output" } } }, false, VisualEngine::equalizer };
    }

private:
    EqEngine::Bands agBands;
    bool agAnalog = false, agValid = false;
    float agDb = 0.0f;
    EqEngine engine;
    int lastPhase = 0;
    juce::SmoothedValue<float> outGain;
};

#ifndef XAZA_NO_PLUGIN_ENTRY
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EqPlugin(); }
#endif
