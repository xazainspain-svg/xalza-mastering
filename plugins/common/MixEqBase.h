#pragma once
#include <JuceHeader.h>
#include "BandChain.h"

namespace xalza
{
/** Base of the XAZA MIX equalisers (CQ1, PQ1): minimum-phase band chain (coefficients ramped per
    sample), colour stage, curve on the screen = the real response, draggable nodes, PluginBase
    auto gain (compensates the EQ and colour level; "output" passes through). */
template <int N>
class MixEqBase : public PluginBase
{
public:
    explicit MixEqBase (juce::AudioProcessorValueTreeState::ParameterLayout l) : PluginBase (std::move (l), Options { true, true, false }) {}

    static void addCommon (juce::AudioProcessorValueTreeState::ParameterLayout& l, int colorModel, float color)
    {
        l.add (choiceParam ("colorModel", "Color model", ColorStage::modelNames(), colorModel));
        l.add (floatParam ("color", "Color", 0.0f, 100.0f, color, "%", 0));
        l.add (floatParam ("output", "Output", -24.0f, 24.0f, 0.0f, "dB", 1));
    }

    /** Fills chain.bands from the parameters. */
    virtual void configure (std::array<EqEngine::Band, N>& bands) = 0;
    /** Node i: frequency / gain parameter ids (empty = not draggable). */
    virtual std::pair<const char*, const char*> nodeParams (int i) const = 0;
    virtual int numNodes() const = 0;

    void prepareDsp (double sr, int block, int ch) override
    {
        chain.prepare (sr);
        color.prepare (sr, block, ch);
        setLatencySamples (color.getLatencySamples());
    }

    void processDsp (juce::AudioBuffer<float>& buffer) override
    {
        configure (chain.bands);
        chain.process (buffer);
        color.process (buffer, param ("color") * 0.01f, choice ("colorModel"), false);
        applyGainRamp (buffer, "output");
    }

    void addVisualHooks (VisualSources& s) override
    {
        s.eqResponseDb = [this] (float hz)
        {
            std::array<EqEngine::Band, N> b {};
            configure (b);
            const auto sr = getSampleRate() > 0 ? getSampleRate() : 48000.0;
            double db = 0.0;
            for (auto& x : b) db += EqEngine::bandDb (x, hz, sr, false);
            const auto ag = flag ("autoGain") ? getAutoGainDb() : 0.0f;
            return (float) db + param ("output") + ag;
        };
        s.eqNodes = [this]
        {
            std::vector<EqNode> v;
            for (int i = 0; i < numNodes(); ++i)
            {
                const auto [f, g] = nodeParams (i);
                v.push_back ({ param (f), g != nullptr ? param (g) : 0.0f, true });
            }
            return v;
        };
        s.setEqNode = [this] (int i, float hz, float db)
        {
            if (i < 0 || i >= numNodes()) return;
            const auto [f, g] = nodeParams (i);
            if (auto* prm = state.getParameter (f)) prm->setValueNotifyingHost (prm->convertTo0to1 (hz));
            if (g != nullptr)
                if (auto* prm = state.getParameter (g)) prm->setValueNotifyingHost (prm->convertTo0to1 (db));
        };
    }

protected:
    static void set (EqEngine::Band& b, bool on, int shape, float hz, float db, float q, int slope = 1)
    {
        b.on = on; b.shape = shape; b.hz = hz; b.gainDb = db; b.q = q; b.slope = slope; b.route = EqEngine::stereo;
    }
    BandChain<N> chain;
    ColorStage color;
};
} // namespace xalza
