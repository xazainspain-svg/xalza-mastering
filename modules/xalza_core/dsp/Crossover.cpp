namespace xalza
{
void Crossover::prepare (const juce::dsp::ProcessSpec& spec, int numBands)
{
    bands = juce::jlimit (2, maxBands, numBands);
    const float defaults[] = { 120.0f, 1000.0f, 6000.0f };
    for (int j = 0; j < maxBands - 1; ++j)
    {
        splits[(size_t) j].prepare (spec);
        for (auto& row : allpass)
        {
            row[(size_t) j].setType (juce::dsp::LinkwitzRileyFilterType::allpass);
            row[(size_t) j].prepare (spec);
        }
        setFrequency (j, defaults[j]);
    }
    for (auto& b : bandBuffers)
        b.setSize ((int) spec.numChannels, (int) spec.maximumBlockSize, false, true, true);
    reset();
}

void Crossover::reset()
{
    for (auto& s : splits) s.reset();
    for (auto& row : allpass)
        for (auto& f : row) f.reset();
}

void Crossover::setFrequency (int splitIndex, float hz)
{
    jassert (splitIndex >= 0 && splitIndex < maxBands - 1);
    splits[(size_t) splitIndex].setCutoffFrequency (hz);
    for (auto& row : allpass)
        row[(size_t) splitIndex].setCutoffFrequency (hz);
}

void Crossover::process (const juce::AudioBuffer<float>& input)
{
    const auto numChannels = juce::jmin (input.getNumChannels(), bandBuffers[0].getNumChannels());
    const auto numSamples = juce::jmin (input.getNumSamples(), bandBuffers[0].getNumSamples());

    for (int ch = 0; ch < numChannels; ++ch)
    {
        const auto* in = input.getReadPointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            auto rest = in[i];
            for (int k = 0; k < bands - 1; ++k)
            {
                float low = 0.0f, high = 0.0f;
                splits[(size_t) k].processSample (ch, rest, low, high);
                for (int j = k + 1; j < bands - 1; ++j)   // align phase with higher splits
                    low = allpass[(size_t) k][(size_t) j].processSample (ch, low);
                bandBuffers[(size_t) k].setSample (ch, i, low);
                rest = high;
            }
            bandBuffers[(size_t) bands - 1].setSample (ch, i, rest);
        }
    }
}

void Crossover::sum (juce::AudioBuffer<float>& output, int numSamples) const
{
    const auto numChannels = juce::jmin (output.getNumChannels(), bandBuffers[0].getNumChannels());
    for (int ch = 0; ch < numChannels; ++ch)
    {
        output.copyFrom (ch, 0, bandBuffers[0], ch, 0, numSamples);
        for (int k = 1; k < bands; ++k)
            output.addFrom (ch, 0, bandBuffers[(size_t) k], ch, 0, numSamples);
    }
}
} // namespace xalza
