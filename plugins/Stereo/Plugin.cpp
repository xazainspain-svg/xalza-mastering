#include <JuceHeader.h>
using namespace xalza;

/** XAZA STEREO: stereo imager with all the usual tools, every one mono compatible by design.
    - 3-band M/S width (phase-coherent LR4 split)
    - Mono maker: side high-passed (LR4) below a chosen frequency
    - Imager: Haas (delayed mid into side) or Decorrelate (allpass-diffused mid into side), above a frequency;
      both only add to S, so the mono sum is untouched
    - Rotation, balance, and a correlation safety that narrows the image when correlation goes negative */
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
        l.add (floatParam ("monoBelow", "Mono below", 20.0f, 400.0f, 20.0f, "Hz", 0, 120.0f));   // 20 = off
        l.add (choiceParam ("imager", "Imager", { "Off", "Haas", "Decorrelate" }, 0));
        l.add (floatParam ("imagerAmount", "Amount", 0.0f, 100.0f, 30.0f, "%", 0));
        l.add (floatParam ("imagerFreq", "Above", 100.0f, 8000.0f, 800.0f, "Hz", 0, 1000.0f));
        l.add (floatParam ("rotation", "Rotation", -45.0f, 45.0f, 0.0f, "deg", 1));
        l.add (floatParam ("balance", "Balance", -100.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("safety", "Safety", 0.0f, 100.0f, 0.0f, "%", 0));
        l.add (floatParam ("output", "Output", -12.0f, 12.0f, 0.0f, "dB", 1));
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        fs = sr;
        const juce::dsp::ProcessSpec mono { sr, (juce::uint32) block, 1 };
        sideLow.prepare (mono);  sideLow.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
        sideHigh.prepare (mono); sideHigh.setType (juce::dsp::LinkwitzRileyFilterType::highpass);
        monoHp.prepare (mono); monoHp.setType (juce::dsp::LinkwitzRileyFilterType::highpass);
        imgHp.prepare (mono);  imgHp.setType (juce::dsp::LinkwitzRileyFilterType::highpass);
        haas.prepare (mono); haas.setMaximumDelayInSamples ((int) (0.03 * sr) + 1); haas.setDelay ((float) (0.012 * sr)); haas.reset();
        const int lens[] = { 113, 337, 509, 761 };
        for (int k = 0; k < 4; ++k)
        {
            ap[(size_t) k].assign ((size_t) juce::jmax (8, (int) (lens[k] * sr / 48000.0)), 0.0f);
            apPos[(size_t) k] = 0;
        }
        corr = 1.0f; safeGain = 1.0f; sLL = sRR = sLR = 0.0f;
    }

    float allpassChain (float x) noexcept
    {
        constexpr float g = 0.6f;
        for (size_t k = 0; k < ap.size(); ++k)
        {
            auto& buf = ap[k];
            auto& pos = apPos[k];
            const float d = buf[(size_t) pos];
            const float y = -g * x + d;
            buf[(size_t) pos] = x + g * y;
            pos = (pos + 1) % (int) buf.size();
            x = y;
        }
        return x;
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        const int n = buffer.getNumSamples();
        if (buffer.getNumChannels() < 2) return;

        // 1. 3-band width on the side only: S' = wMid*S + (wLow-wMid)*LP(S) + (wHigh-wMid)*HP(S).
        //    The mid is never filtered, and equal widths are an exact gain (no crossover phase).
        sideLow.setCutoffFrequency (param ("split1"));
        sideHigh.setCutoffFrequency (juce::jmax (param ("split2"), param ("split1") * 2.0f));
        {
            const float wl = param ("wLow") * 0.01f, wm = param ("wMid") * 0.01f, wh = param ("wHigh") * 0.01f;
            auto* l = buffer.getWritePointer (0);
            auto* r = buffer.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                const float m = 0.5f * (l[i] + r[i]), sIn = 0.5f * (l[i] - r[i]);
                const float lo = sideLow.processSample (0, sIn), hi = sideHigh.processSample (0, sIn);
                const float sOut = wm * sIn + (wl - wm) * lo + (wh - wm) * hi;
                l[i] = m + sOut; r[i] = m - sOut;
            }
        }

        // 2. mono maker, imager, rotation, safety, balance (sample loop in M/S)
        const bool mono = param ("monoBelow") > 21.0f;
        if (mono) monoHp.setCutoffFrequency (param ("monoBelow"));
        const int imager = choice ("imager");
        const float amount = param ("imagerAmount") * 0.01f;
        imgHp.setCutoffFrequency (param ("imagerFreq"));
        const float rot = juce::degreesToRadians (param ("rotation"));
        const float cr = std::cos (rot), sr = std::sin (rot);
        const float safety = param ("safety") * 0.01f;
        const float corrCoeff = std::exp (-1.0f / (0.3f * (float) fs)), gainCoeff = std::exp (-1.0f / (0.05f * (float) fs));
        const float bal = param ("balance") * 0.01f;
        const float gl = juce::jmin (1.0f, 1.0f - bal), gr = juce::jmin (1.0f, 1.0f + bal);
        auto* L = buffer.getWritePointer (0);
        auto* R = buffer.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            float m = 0.5f * (L[i] + R[i]), s = 0.5f * (L[i] - R[i]);
            if (mono) s = monoHp.processSample (0, s);
            if (imager > 0)
            {
                const float hm = imgHp.processSample (0, m);
                float add;
                if (imager == 1) { haas.pushSample (0, hm); add = haas.popSample (0); }
                else add = allpassChain (hm);
                s += amount * add;
            }
            float l = m + s, r = m - s;
            if (rot != 0.0f) { const float l2 = cr * l - sr * r, r2 = sr * l + cr * r; l = l2; r = r2; }

            // correlation safety: narrow the side when the running correlation turns negative
            sLL = corrCoeff * sLL + (1.0f - corrCoeff) * l * l;
            sRR = corrCoeff * sRR + (1.0f - corrCoeff) * r * r;
            sLR = corrCoeff * sLR + (1.0f - corrCoeff) * l * r;
            corr = sLR / std::sqrt (sLL * sRR + 1.0e-12f);
            const float target = 1.0f - safety * juce::jlimit (0.0f, 1.0f, -corr * 2.0f);
            safeGain = gainCoeff * safeGain + (1.0f - gainCoeff) * target;
            if (safety > 0.0f)
            {
                const float mm = 0.5f * (l + r), ss = 0.5f * (l - r) * safeGain;
                l = mm + ss; r = mm - ss;
            }
            L[i] = l * gl; R[i] = r * gr;
        }
        applyGainRamp (buffer, "output");
    }

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Master Wide Highs", { { "wHigh", 125.0f }, { "wMid", 105.0f } } },
            { "Mono Bass 120 Hz", { { "monoBelow", 120.0f } } },
            { "Tighten Center", { { "wLow", 70.0f }, { "wMid", 90.0f } } },
            { "Haas Air", { { "imager", 1.0f }, { "imagerAmount", 25.0f }, { "imagerFreq", 2000.0f } } },
            { "Decorrelated Width", { { "imager", 2.0f }, { "imagerAmount", 30.0f }, { "imagerFreq", 800.0f }, { "safety", 50.0f } } },
            { "Mono Safe Wide", { { "wMid", 120.0f }, { "wHigh", 130.0f }, { "monoBelow", 100.0f }, { "safety", 70.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Stereo", "Stereo imager",
                 { { "Width", { "split1", "split2", "wLow", "wMid", "wHigh" } },
                   { "Imager", { "imager", "imagerAmount", "imagerFreq" } },
                   { "Mono / safety", { "monoBelow", "safety" } },
                   { "Output", { "rotation", "balance", "output" } } },
                 false, VisualEngine::vectorscope };
    }

private:
    double fs = 48000.0;
    juce::dsp::LinkwitzRileyFilter<float> sideLow, sideHigh;
    juce::dsp::LinkwitzRileyFilter<float> monoHp, imgHp;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> haas { 4096 };
    std::array<std::vector<float>, 4> ap;
    std::array<int, 4> apPos {};
    float corr = 1.0f, safeGain = 1.0f, sLL = 0.0f, sRR = 0.0f, sLR = 0.0f;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StereoPlugin(); }
