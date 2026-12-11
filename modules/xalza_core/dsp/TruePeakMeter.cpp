namespace xalza
{
void TruePeakMeter::prepare (double, int maxBlockSize, int numChannels)
{
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        (size_t) numChannels, 2, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true);
    oversampler->initProcessing ((size_t) maxBlockSize);
    reset();
}

void TruePeakMeter::reset()
{
    if (oversampler != nullptr)
        oversampler->reset();
    maxPeak = 0.0f;
    blockPeak = 0.0f;
}

void TruePeakMeter::process (const juce::AudioBuffer<float>& buffer)
{
    if (oversampler == nullptr)
        return;

    const auto numChannels = juce::jmin ((size_t) buffer.getNumChannels(), oversampler->numChannels);
    juce::dsp::AudioBlock<const float> in (buffer.getArrayOfReadPointers(), numChannels,
                                           (size_t) buffer.getNumSamples());
    auto up = oversampler->processSamplesUp (in);

    float peak = 0.0f;
    for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
    {
        const auto r = juce::FloatVectorOperations::findMinAndMax (up.getChannelPointer (ch),
                                                                    (int) up.getNumSamples());
        peak = juce::jmax (peak, std::abs (r.getStart()), std::abs (r.getEnd()));
    }
    blockPeak = peak;
    if (peak > maxPeak.load())
        maxPeak = peak;
}
} // namespace xalza
