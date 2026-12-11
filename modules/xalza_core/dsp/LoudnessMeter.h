#pragma once

namespace xalza
{
/** ITU-R BS.1770-4 / EBU R128 loudness meter.
    Momentary (400 ms), short-term (3 s), integrated (gated) and loudness range (EBU Tech 3342).
    process() is real-time safe; getters are thread-safe. */
class LoudnessMeter
{
public:
    static constexpr float silence = -100.0f;

    void prepare (double sampleRate, int numChannels);
    void reset();                                   // audio thread only
    void process (const juce::AudioBuffer<float>& buffer);

    float getMomentary() const noexcept  { return momentary.load(); }
    float getShortTerm() const noexcept  { return shortTerm.load(); }
    float getIntegrated() const noexcept { return integrated.load(); }
    float getRange() const noexcept      { return range.load(); }

private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double z1 = 0, z2 = 0;
        double process (double x) noexcept
        {
            const auto y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    struct Histogram
    {
        static constexpr double minLufs = -70.0, maxLufs = 10.0, binWidth = 0.1;
        static constexpr int numBins = (int) ((maxLufs - minLufs) / binWidth);
        std::array<uint32_t, numBins> counts {};
        std::array<double, numBins> energy {};
        void clear() { counts.fill (0); energy.fill (0.0); }
        void add (double meanSquare);
        double gatedMean (double gateLufs, uint64_t& countOut) const;
    };

    void finishSubBlock();
    static double toLufs (double meanSquare) noexcept;

    std::vector<std::array<Biquad, 2>> filters;
    int subBlockSize = 4800, subBlockPos = 0;
    double subBlockSum = 0.0;

    static constexpr int ringSize = 30;             // 30 x 100 ms = 3 s
    std::array<double, ringSize> ring {};
    int ringPos = 0, ringFilled = 0;

    Histogram integratedHist, rangeHist;

    std::atomic<float> momentary { silence }, shortTerm { silence },
                       integrated { silence }, range { 0.0f };
};
} // namespace xalza
