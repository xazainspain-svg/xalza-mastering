#pragma once

namespace xalza
{
/** True-peak meter (ITU-R BS.1770 Annex 2) using 4x oversampling.
    Measures only: the input buffer is not modified and no latency is added. */
class TruePeakMeter
{
public:
    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();
    void process (const juce::AudioBuffer<float>& buffer);

    /** Highest true peak since the last reset, in dBTP. */
    float getMaxDb() const noexcept      { return juce::Decibels::gainToDecibels (maxPeak.load(), -100.0f); }
    /** Highest true peak of the most recent block, in dBTP. */
    float getCurrentDb() const noexcept  { return juce::Decibels::gainToDecibels (blockPeak.load(), -100.0f); }

private:
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    std::atomic<float> maxPeak { 0.0f }, blockPeak { 0.0f };
};
} // namespace xalza
