#pragma once

namespace xalza
{
/** Brickwall limiter with look-ahead, adjustable stereo link and program-dependent release.

    Per channel: required gain -> (stereo link) -> sliding minimum (L+1) -> release envelope
    -> moving average (L). The moving average gives a smooth attack ramp that reaches the required
    gain exactly when the peak leaves the delay line, so the output never exceeds the ceiling
    (sample peak at the rate it runs: run it oversampled for true-peak control).

    Auto release: a slow envelope tracks the average gain reduction; the fast envelope only
    recovers quickly up to that level, then slowly. Dense material pumps less, transients recover fast.
    Real-time safe after prepare(). */
class LookaheadLimiter
{
public:
    static constexpr int maxChannels = 8;

    /** truePeak: detect inter-sample peaks (8x sinc) at the base rate, so the output stays under
        the ceiling in dBTP without running the limiter oversampled (latency grows by getDetectorDelay()). */
    /** detectorTaps: 96 (standard) or fewer for a low-latency mode; shorter kernels get a larger
        safety margin (0.98 -> 0.95) so the output stays under the ceiling in dBTP. */
    void prepare (double sampleRate, int numChannels, double lookaheadMs, bool truePeak = false, int detectorTaps = 96);
    void reset();

    void setCeiling (float linearGain) noexcept   { ceiling = linearGain; }
    float getCeiling() const noexcept             { return ceiling; }
    void setReleaseMs (float ms) noexcept;
    /** Hold the reduction this long after a peak before releasing (0..20 ms): with a hold longer
        than half a bass period the gain stops following the waveform, so low-frequency THD drops. */
    void setHoldMs (float ms) noexcept            { holdSamples = (int) std::round (juce::jlimit (0.0f, 20.0f, ms) * 0.001 * sampleRate); }
    void setAutoRelease (float amount01) noexcept { autoRelease = juce::jlimit (0.0f, 1.0f, amount01); }
    void setStereoLink (float amount01) noexcept  { link = juce::jlimit (0.0f, 1.0f, amount01); }

    int getLatencySamples() const noexcept        { return lookahead + preDelay; }

    void process (const juce::dsp::AudioBlock<float>& block) noexcept;

    /** Lowest gain applied since the previous call (linear). For GUI meters. */
    float popMinGain() noexcept                   { return minGainSinceRead.exchange (1.0f); }

private:
    struct GainPath
    {
        std::vector<float> qValue;
        std::vector<int64_t> qIndex;
        int qHead = 0, qTail = 0;
        std::vector<float> boxBuf;
        double boxSum = 0.0;
        float fast = 1.0f, slow = 1.0f;
        std::vector<float> delay;
    };

    double sampleRate = 44100.0;
    int holdSamples = 0, maxHold = 0;
    int lookahead = 64, qCap = 0, numCh = 0, boxPos = 0, delayPos = 0;
    int64_t sampleIndex = 0;
    float ceiling = 1.0f, releaseCoeff = 0.999f, slowCoeff = 0.9999f;
    float autoRelease = 0.0f, link = 1.0f;
    std::vector<GainPath> paths;

    static constexpr int spread = 4;   // gain held flat +-spread samples around a true peak
    bool tp = false;
    float tpMargin = 0.98f;
    int preDelay = 0, prePos = 0, spreadPos = 0;
    TruePeakDetector detector;
    std::vector<std::vector<float>> pre, spreadBuf;

    std::atomic<float> minGainSinceRead { 1.0f };
};
} // namespace xalza
