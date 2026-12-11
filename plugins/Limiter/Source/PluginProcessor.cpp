#include "PluginProcessor.h"
#include "PluginEditor.h"

LimiterProcessor::LimiterProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XalzaLimiter", createLayout())
{
    inputParam = state.getRawParameterValue ("input");
    ceilingParam = state.getRawParameterValue ("ceiling");
    releaseParam = state.getRawParameterValue ("release");
    clipParam = state.getRawParameterValue ("clip");
    autoReleaseParam = state.getRawParameterValue ("autoRelease");
    linkParam = state.getRawParameterValue ("link");
    deltaParam = state.getRawParameterValue ("delta");
    unityParam = state.getRawParameterValue ("unity");
}

juce::AudioProcessorValueTreeState::ParameterLayout LimiterProcessor::createLayout()
{
    using namespace juce;
    auto units = [] (const char* unit, int decimals)
    {
        return AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction (
            [unit, decimals] (float v, int) { return String (v, decimals) + " " + unit; });
    };
    auto db = units ("dB", 1);
    return {
        std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Input",
                                               NormalisableRange<float> (0.0f, 24.0f, 0.1f), 0.0f, db),
        std::make_unique<AudioParameterFloat> (ParameterID { "ceiling", 1 }, "Ceiling",
                                               NormalisableRange<float> (-6.0f, 0.0f, 0.1f), -1.0f,
                                               units ("dBTP", 1)),
        std::make_unique<AudioParameterFloat> (ParameterID { "release", 1 }, "Release",
                                               NormalisableRange<float> (1.0f, 1000.0f, 0.1f, 0.35f), 100.0f,
                                               units ("ms", 0)),
        // Soft clipper before the limiter: 0 = off, 100 = clipper threshold at the ceiling
        std::make_unique<AudioParameterFloat> (ParameterID { "clip", 1 }, "Clip",
                                               NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
                                               units ("%", 0)),
        std::make_unique<AudioParameterFloat> (ParameterID { "autoRelease", 1 }, "Auto release",
                                               NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                                               units ("%", 0)),
        std::make_unique<AudioParameterFloat> (ParameterID { "link", 1 }, "Stereo link",
                                               NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                               units ("%", 0)),
        std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false),
        std::make_unique<AudioParameterBool> (ParameterID { "unity", 1 }, "Unity gain", false),
    };
}

bool LimiterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && out == layouts.getMainInputChannelSet();
}

void LimiterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto numChannels = getTotalNumOutputChannels();
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        (size_t) numChannels, oversamplingOrder,
        juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
    oversampler->initProcessing ((size_t) samplesPerBlock);

    const auto factor = (int) oversampler->getOversamplingFactor();
    // Look-ahead in base-rate samples, kept a multiple of the factor so latency is an integer
    const auto baseLookahead = juce::jmax (1, (int) std::round (lookaheadMs * 0.001 * sampleRate));
    limiter.prepare (sampleRate * factor, numChannels, 1000.0 * baseLookahead / sampleRate);
    outputMeter.prepare (sampleRate, samplesPerBlock, numChannels);
    outputLoudness.prepare (sampleRate, numChannels);
    inputTap.setSampleRate (sampleRate);
    outputTap.setSampleRate (sampleRate);

    inputGain.reset (sampleRate, 0.05);
    inputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (inputParam->load()));

    const auto latency = (int) oversampler->getLatencyInSamples() + baseLookahead;
    setLatencySamples (latency);

    dryDelay.prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    dryDelay.setMaximumDelayInSamples (latency + 1);
    dryDelay.setDelay ((float) latency);
    dryBuffer.setSize (numChannels, samplesPerBlock);
}

void LimiterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    inputGain.setTargetValue (juce::Decibels::decibelsToGain (inputParam->load()));
    limiter.setCeiling (juce::Decibels::decibelsToGain (ceilingParam->load()));
    limiter.setReleaseMs (releaseParam->load());
    limiter.setAutoRelease (autoReleaseParam->load() * 0.01f);
    limiter.setStereoLink (linkParam->load() * 0.01f);

    const auto clipAmount = clipParam->load() * 0.01f;
    clipper.threshold = limiter.getCeiling() * juce::Decibels::decibelsToGain (6.0f * (1.0f - clipAmount));

    if (inputGain.isSmoothing())
    {
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto g = inputGain.getNextValue();
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.getWritePointer (ch)[i] *= g;
        }
    }
    else
    {
        buffer.applyGain (inputGain.getTargetValue());
    }

    inputTap.push (buffer);

    const auto numSamples = buffer.getNumSamples();
    const auto delta = deltaParam->load() > 0.5f;
    if (dryBuffer.getNumSamples() < numSamples)   // host exceeded the announced block size
        dryBuffer.setSize (buffer.getNumChannels(), numSamples, false, false, true);
    if (delta)
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    juce::dsp::AudioBlock<float> block (buffer);
    auto up = oversampler->processSamplesUp (block);
    if (clipAmount > 0.0f)
        clipper.process (up);
    limiter.process (up);
    oversampler->processSamplesDown (block);

    // Dry path stays latency-aligned even when delta is off, so toggling is click-free in timing
    juce::dsp::AudioBlock<float> dryBlock (dryBuffer.getArrayOfWritePointers(),
                                           (size_t) buffer.getNumChannels(), (size_t) numSamples);
    if (! delta)
        dryBlock.clear();
    for (size_t ch = 0; ch < dryBlock.getNumChannels(); ++ch)
        for (size_t i = 0; i < dryBlock.getNumSamples(); ++i)
        {
            dryDelay.pushSample ((int) ch, dryBlock.getSample ((int) ch, (int) i));
            dryBlock.setSample ((int) ch, (int) i, dryDelay.popSample ((int) ch));
        }
    if (delta)   // listen to what the clipper + limiter remove
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            buffer.applyGain (ch, 0, numSamples, -1.0f);
            buffer.addFrom (ch, 0, dryBuffer, ch, 0, numSamples);
        }

    outputMeter.process (buffer);
    outputLoudness.process (buffer);
    outputTap.push (buffer);

    // Unity gain: monitor at the input level to judge tone, not loudness (meters show the real output)
    if (unityParam->load() > 0.5f && ! delta)
        buffer.applyGain (1.0f / inputGain.getCurrentValue());
}

juce::AudioProcessorEditor* LimiterProcessor::createEditor()
{
    return new LimiterEditor (*this);
}

void LimiterProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void LimiterProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LimiterProcessor();
}

