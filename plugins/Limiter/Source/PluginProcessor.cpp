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
    latencyParam = state.getRawParameterValue ("latency");
    bypassParam = state.getRawParameterValue ("bypass");
    claudeLink = std::make_unique<xalza::ClaudeBridge> (xalza::ClaudeBridge::Host {
        this, &linkTap,
        [this]
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("lufs_momentary", outputLoudness.getMomentary());
            o->setProperty ("lufs_short_term", outputLoudness.getShortTerm());
            o->setProperty ("lufs_integrated", outputLoudness.getIntegrated());
            o->setProperty ("lra_lu", outputLoudness.getRange());
            o->setProperty ("true_peak_dbtp", outputMeter.getCurrentDb());
            o->setProperty ("true_peak_max_dbtp", outputMeter.getMaxDb());
            return juce::var (o);
        },
        [this] { linkMeterReset = true; }, {}, {} });
}

LimiterProcessor::~LimiterProcessor()
{
    claudeLink.reset();
}

void LimiterProcessor::updateTrackProperties (const TrackProperties& properties)
{
    if (claudeLink != nullptr && properties.name.has_value())
        claudeLink->setTrackName (*properties.name);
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
        std::make_unique<AudioParameterChoice> (ParameterID { "latency", 1 }, "Latency", juce::StringArray { "Standard", "Low" }, 0),
        std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false),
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
    const int factor = sampleRate <= 50000.0 ? 8 : (sampleRate <= 100000.0 ? 4 : 2);
    // Standard: 64-tap oversampler + 1.5 ms look-ahead, 96-tap detector (187 samples at 48 kHz)
    // Low: 32-tap oversampler (flat to 20 kHz) + 0.5 ms look-ahead, 32-tap detector (75 samples)
    oversamplers[0].prepare (numChannels, factor, 64, samplesPerBlock);
    oversamplers[1].prepare (numChannels, factor, 32, samplesPerBlock, 1.0, 7.0);
    const auto osLatency = oversamplers[0].getLatencyInSamples();

    clipBypassDelay.prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    clipBypassDelay.setMaximumDelayInSamples (osLatency + 1);
    clipBypassDelay.setDelay ((float) osLatency);
    clipBypass.setSize (numChannels, samplesPerBlock);
    clipBlend.reset (sampleRate, 0.02);
    clipBlend.setCurrentAndTargetValue (clipParam->load() > 0.0f ? 1.0f : 0.0f);
    clipThreshold.reset (sampleRate * factor, 0.02);
    clipThreshold.setCurrentAndTargetValue (1.0f);

    limiters[0].prepare (sampleRate, numChannels, lookaheadMs, true);
    limiters[1].prepare (sampleRate, numChannels, 0.5, true, 32);
    outputMeter.prepare (sampleRate, samplesPerBlock, numChannels);
    outputLoudness.prepare (sampleRate, numChannels);
    hostBypass.setBypassed (bypassParam->load() > 0.5f);
    hostBypass.prepare (sampleRate, samplesPerBlock, numChannels);
    inputTap.setSampleRate (sampleRate);
    outputTap.setSampleRate (sampleRate);
    linkTap.setSampleRate (sampleRate);

    inputGain.reset (sampleRate, 0.05);
    inputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (inputParam->load()));

    const auto maxLatency = osLatency + limiters[0].getLatencySamples();
    dryDelay.prepare ({ sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numChannels });
    dryDelay.setMaximumDelayInSamples (maxLatency + 1);
    dryBuffer.setSize (numChannels, samplesPerBlock);
    applyLatencyMode (latencyParam->load() > 0.5f);
}

void LimiterProcessor::applyLatencyMode (bool newLow)
{
    low = newLow;
    auto& os = oversamplers[low ? 1 : 0];
    os.reset(); activeLimiter().reset();
    clipBypassDelay.reset(); dryDelay.reset();
    clipBypassDelay.setDelay ((float) os.getLatencyInSamples());
    const auto latency = os.getLatencyInSamples() + activeLimiter().getLatencySamples();
    dryDelay.setDelay ((float) latency);
    setLatencySamples (latency);
}

void LimiterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    if (linkMeterReset.exchange (false))
    {
        outputMeter.reset();
        outputLoudness.reset();
    }
    juce::ScopedNoDenormals noDenormals;
    if ((latencyParam->load() > 0.5f) != low) applyLatencyMode (latencyParam->load() > 0.5f);
    auto& oversampler = oversamplers[low ? 1 : 0];
    auto& limiter = activeLimiter();
    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
    hostBypass.setBypassed (forceBypass || bypassParam->load() > 0.5f);
    hostBypass.pushInput (buffer);

    inputGain.setTargetValue (juce::Decibels::decibelsToGain (inputParam->load()));
    limiter.setCeiling (juce::Decibels::decibelsToGain (ceilingParam->load()));
    limiter.setReleaseMs (releaseParam->load());
    limiter.setHoldMs (juce::jmin (10.0f, releaseParam->load()));
    limiter.setAutoRelease (autoReleaseParam->load() * 0.01f);
    limiter.setStereoLink (linkParam->load() * 0.01f);

    const auto clipAmount = clipParam->load() * 0.01f;
    clipThreshold.setTargetValue (limiter.getCeiling() * juce::Decibels::decibelsToGain (6.0f * (1.0f - clipAmount)));
    clipBlend.setTargetValue (clipAmount > 0.0f ? 1.0f : 0.0f);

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
    if (clipBypass.getNumSamples() < numSamples)
        clipBypass.setSize (buffer.getNumChannels(), numSamples, false, false, true);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* src = buffer.getReadPointer (ch);
        auto* dst = clipBypass.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            clipBypassDelay.pushSample (ch, src[i]);
            dst[i] = clipBypassDelay.popSample (ch);
        }
    }
    {
        auto up = oversampler.processSamplesUp (block);
        const auto upN = (int) up.getNumSamples();
        for (int i = 0; i < upN; ++i)
        {
            clipper.threshold = clipThreshold.getNextValue();
            for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
                up.setSample ((int) ch, i, clipper.processSample (up.getSample ((int) ch, i)));
        }
        oversampler.processSamplesDown (block);
    }
    for (int i = 0; i < numSamples; ++i)   // crossfade clipper in/out (both paths share the latency)
    {
        const auto b = clipBlend.getNextValue();
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.setSample (ch, i, clipBypass.getSample (ch, i) + (buffer.getSample (ch, i) - clipBypass.getSample (ch, i)) * b);
    }
    limiter.process (block);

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
    linkTap.push (buffer);   // no-op unless Claude Link is on

    // Unity gain: monitor at the input level to judge tone, not loudness (meters show the real output)
    if (unityParam->load() > 0.5f && ! delta)
        buffer.applyGain (1.0f / inputGain.getCurrentValue());

    // host bypass: the input delayed by the latency, crossfaded (meters above keep showing the limiter)
    hostBypass.apply (buffer, getLatencySamples());
}

void LimiterProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    forceBypass = true;   // hosts that ignore getBypassParameter(): same delay-compensated path
    processBlock (buffer, midi);
    forceBypass = false;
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

