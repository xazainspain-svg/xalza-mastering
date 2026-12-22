#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

AudioProcessorValueTreeState::ParameterLayout LoudnessAnalyzerProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    StringArray names;
    for (const auto& t : xaza::lufs::targets) names.add (t.name);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "target", 1 }, "Target", names, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "customlufs", 1 }, "Custom LUFS", NormalisableRange<float> (-36.0f, -5.0f, 0.1f), -14.0f,
                                                  AudioParameterFloatAttributes().withLabel ("LUFS")));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "customtp", 1 }, "Custom True Peak", NormalisableRange<float> (-6.0f, 0.0f, 0.1f), -1.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dBTP")));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "pause", 1 }, "Pause", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "resetonplay", 1 }, "Reset On Play", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

LoudnessAnalyzerProcessor::LoudnessAnalyzerProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XazaLoudnessAnalyzer", createLayout())
{
    bypassParam = dynamic_cast<AudioParameterBool*> (state.getParameter ("bypass"));
}

bool LoudnessAnalyzerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

xaza::lufs::Target LoudnessAnalyzerProcessor::currentTarget() const
{
    const int i = jlimit (0, (int) xaza::lufs::targets.size() - 1, (int) state.getRawParameterValue ("target")->load());
    auto t = xaza::lufs::targets[(size_t) i];
    if (i == (int) xaza::lufs::targets.size() - 1)
    {
        t.lufs = state.getRawParameterValue ("customlufs")->load();
        t.truePeakDb = state.getRawParameterValue ("customtp")->load();
    }
    return t;
}

void LoudnessAnalyzerProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, jmax (1, getTotalNumInputChannels()));
    setLatencySamples (0);
}

void LoudnessAnalyzerProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    const xazaui::VisualTap::Block visualBlock (visualTap, buffer);
    const int n = buffer.getNumSamples(), chans = jmin (2, getTotalNumInputChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0 || chans == 0) return;

    // reset the measurement when the host transport starts (optional)
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            const bool playing = pos->getIsPlaying();
            if (playing && ! wasPlaying && state.getRawParameterValue ("resetonplay")->load() > 0.5f) engine.requestReset();
            wasPlaying = playing;
        }
    engine.setPaused (state.getRawParameterValue ("pause")->load() > 0.5f);
    const float* ptrs[2] = { buffer.getReadPointer (0), buffer.getReadPointer (chans > 1 ? 1 : 0) };
    engine.process (ptrs, n);   // measurement only: the audio passes untouched (bypass changes nothing audible)
}

void LoudnessAnalyzerProcessor::getStateInformation (MemoryBlock& destData)
{
    auto s = state.copyState();
    s.setProperty ("formatVersion", 1, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, destData);
}

void LoudnessAnalyzerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* LoudnessAnalyzerProcessor::createEditor() { return new LoudnessAnalyzerEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LoudnessAnalyzerProcessor(); }
