#pragma once

namespace xalza
{
/** Phase-coherent multiband splitter (2 to 4 bands) built from 4th-order Linkwitz-Riley filters.
    Lower bands get all-pass compensation, so the bands sum back to a flat (all-pass) response.
    Base for multiband dynamics, imaging and saturation. Real-time safe after prepare(). */
class Crossover
{
public:
    static constexpr int maxBands = 4;

    void prepare (const juce::dsp::ProcessSpec& spec, int numBands);
    void reset();
    void setFrequency (int splitIndex, float hz);   // splitIndex in [0, numBands - 2]

    /** Splits the first numSamples of input into the internal band buffers. */
    void process (const juce::AudioBuffer<float>& input);

    int getNumBands() const noexcept                         { return bands; }
    juce::AudioBuffer<float>& getBand (int i) noexcept       { return bandBuffers[(size_t) i]; }

    /** Sums all bands into output (overwrites it). */
    void sum (juce::AudioBuffer<float>& output, int numSamples) const;

private:
    using LR = juce::dsp::LinkwitzRileyFilter<float>;
    int bands = 2;
    std::array<LR, maxBands - 1> splits;
    // allpass[k][j]: compensation for band k at split j (j > k)
    std::array<std::array<LR, maxBands - 1>, maxBands - 1> allpass;
    std::array<juce::AudioBuffer<float>, maxBands> bandBuffers;
};
} // namespace xalza
