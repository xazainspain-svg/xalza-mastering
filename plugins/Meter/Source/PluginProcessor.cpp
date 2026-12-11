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
    tap.setSampleRate (sampleRate);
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
    tap.push (buffer);
}

void MeterProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree root ("XazaScope");
    root.addChild (visualState.createCopy(), -1, nullptr);
    if (auto xml = root.createXml())
        copyXmlToBinary (*xml, dest);
}

void MeterProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        const auto root = juce::ValueTree::fromXml (*xml);
        if (auto v = root.getChildWithName ("VISUAL"); v.isValid())
            visualState.copyPropertiesFrom (v, nullptr);
    }
}

juce::AudioProcessorEditor* MeterProcessor::createEditor()
{
    return new MeterEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MeterProcessor();
}

