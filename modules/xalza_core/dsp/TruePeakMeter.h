#pragma once

namespace xalza
{
/** True-peak meter (ITU-R BS.1770 Annex 2, 8x): the same 8x sinc interpolation as the limiter's
    detector (96 taps), so meter and limiter agree and no half-band ripple over-reads.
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
    TruePeakDetector detector;
    int channels = 0;
    std::atomic<float> maxPeak { 0.0f }, blockPeak { 0.0f };
};
} // namespace xalza
