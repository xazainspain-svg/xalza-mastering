#include <JuceHeader.h>
using namespace xalza;

/** XAZA EQ: 5-band mastering EQ (low shelf, 3 bells, high shelf) + HPF/LPF, stereo / mid / side.
    Coefficients are recomputed per block; the UI draws the exact same curve. */
class EqPlugin : public PluginBase
{
public:
    static constexpr int numBands = 5;
    EqPlugin() : PluginBase (layout()) {}

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        const float freqs[] = { 80, 250, 1000, 4000, 12000 };
        for (int b = 0; b < numBands; ++b)
        {
            const auto n = juce::String (b + 1);
            l.add (floatParam ("f" + n, "Freq " + n, 20.0f, 20000.0f, freqs[b], "Hz", 0, 1000.0f));
            l.add (floatParam ("g" + n, "Gain " + n, -18.0f, 18.0f, 0.0f, "dB", 1));
            l.add (floatParam ("q" + n, "Q " + n, 0.2f, 8.0f, (b == 0 || b == 4) ? 0.71f : 1.0f, "", 2, 1.0f));
        }
        l.add (floatParam ("hpf", "HPF", 10.0f, 300.0f, 10.0f, "Hz", 0, 40.0f));
        l.add (floatParam ("lpf", "LPF", 3000.0f, 22000.0f, 22000.0f, "Hz", 0, 12000.0f));
        l.add (choiceParam ("msMode", "Mode", { "Stereo", "Mid", "Side" }, 0));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    BiquadCoeffs bandCoeffs (int b, double fs) const
    {
        const auto n = juce::String (b + 1);
        const auto type = b == 0 ? BiquadCoeffs::lowShelf : b == numBands - 1 ? BiquadCoeffs::highShelf : BiquadCoeffs::peak;
        return BiquadCoeffs::make (type, fs, param ("f" + n), param ("q" + n), param ("g" + n));
    }

    float responseDb (float hz) const
    {
        const auto fs = getSampleRate() > 0 ? getSampleRate() : 48000.0;
        double db = 0;
        for (int b = 0; b < numBands; ++b) db += bandCoeffs (b, fs).magnitudeDb (hz, fs);
        if (param ("hpf") > 10.5f) db += BiquadCoeffs::make (BiquadCoeffs::highPass, fs, param ("hpf"), 0.707, 0).magnitudeDb (hz, fs);
        if (param ("lpf") < 21500.0f) db += BiquadCoeffs::make (BiquadCoeffs::lowPass, fs, param ("lpf"), 0.707, 0).magnitudeDb (hz, fs);
        return (float) db;
    }

    void prepareDsp (double sr, int, int) override
    {
        fs = sr;
        for (auto& f : filters) f.reset();
        hp.reset(); lp.reset();
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        for (int b = 0; b < numBands; ++b) filters[(size_t) b].setCoeffs (bandCoeffs (b, fs));
        const auto useHp = param ("hpf") > 10.5f, useLp = param ("lpf") < 21500.0f;
        if (useHp) hp.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, fs, param ("hpf"), 0.707, 0));
        if (useLp) lp.setCoeffs (BiquadCoeffs::make (BiquadCoeffs::lowPass, fs, param ("lpf"), 0.707, 0));

        juce::dsp::AudioBlock<float> block (buffer);
        const auto mode = choice ("msMode");
        const auto ms = mode > 0 && buffer.getNumChannels() > 1;
        if (ms) midside::encode (block);
        auto target = ms ? block.getSingleChannelBlock (mode == 1 ? 0 : 1) : block;
        for (auto& f : filters) f.process (target);
        if (useHp) hp.process (target);
        if (useLp) lp.process (target);
        if (ms) midside::decode (block);
        block.multiplyBy (juce::Decibels::decibelsToGain (param ("output")));
    }

    void addVisualHooks (VisualSources& s) override
    {
        s.eqResponseDb = [this] (float hz) { return responseDb (hz); };
        s.eqNodes = [this]
        {
            std::vector<EqNode> nodes;
            for (int b = 0; b < numBands; ++b)
                nodes.push_back ({ param ("f" + juce::String (b + 1)), param ("g" + juce::String (b + 1)), true });
            return nodes;
        };
        s.setEqNode = [this] (int i, float hz, float db)
        {
            for (auto [id, v] : { std::pair { "f", hz }, std::pair { "g", db } })
                if (auto* p = state.getParameter (id + juce::String (i + 1)))
                    p->setValueNotifyingHost (p->convertTo0to1 (v));
        };
    }

    EditorSpec editorSpec() const override
    {
        EditorSpec s { "EQ", "5-band mastering equaliser", {}, false, VisualEngine::equalizer };
        for (int b = 0; b < numBands; ++b)
        {
            const auto n = juce::String (b + 1);
            const char* names[] = { "Low shelf", "Low mid", "Mid", "High mid", "High shelf" };
            s.groups.push_back ({ names[b], { "f" + n, "g" + n, "q" + n } });
        }
        s.groups.push_back ({ "Filters / output", { "hpf", "lpf", "msMode", "output" } });
        return s;
    }

private:
    double fs = 48000.0;
    std::array<Biquad, numBands> filters;
    Biquad hp, lp;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EqPlugin(); }
