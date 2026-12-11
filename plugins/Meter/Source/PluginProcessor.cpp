#include "PluginProcessor.h"
#include "PluginEditor.h"

MeterProcessor::MeterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

bool MeterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && out == layouts.getMainInputChannelSet();
}

void MeterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    loudness.prepare (sampleRate, getTotalNumInputChannels());
    truePeak.prepare (sampleRate, samplesPerBlock, getTotalNumInputChannels());
}

void MeterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (resetRequested.exchange (false))
    {
        loudness.reset();
        truePeak.reset();
    }
    loudness.process (buffer);   // audio passes through untouched
    truePeak.process (buffer);
}

juce::AudioProcessorEditor* MeterProcessor::createEditor()
{
    return new MeterEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MeterProcessor();
}
