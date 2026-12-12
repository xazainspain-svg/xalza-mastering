namespace xalza
{
void TruePeakMeter::prepare (double, int, int numChannels)
{
    channels = numChannels;
    detector.prepare (numChannels, 8, 96);
    reset();
}

void TruePeakMeter::reset()
{
    detector.reset();
    maxPeak = 0.0f;
    blockPeak = 0.0f;
}

void TruePeakMeter::process (const juce::AudioBuffer<float>& buffer)
{
    const auto numChannels = juce::jmin (buffer.getNumChannels(), channels);
    const auto n = buffer.getNumSamples();
    float peak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        const auto* d = buffer.getReadPointer (ch);
        for (int i = 0; i < n; ++i)
            peak = juce::jmax (peak, detector.push (ch, d[i]));
    }
    blockPeak = peak;
    if (peak > maxPeak.load())
        maxPeak = peak;
}
} // namespace xalza
