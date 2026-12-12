#pragma once

namespace xalza
{
/** Kaiser-windowed sinc kernel shared by the oversampler and the true-peak detector.
    t in base-rate samples, fc = cutoff relative to the base Nyquist, half = support (T/2). */
inline double windowedSinc (double t, double fc, double half, double beta) noexcept
{
    if (std::abs (t) >= half) return 0.0;
    const auto x = juce::MathConstants<double>::pi * fc * t;
    const auto s = std::abs (x) < 1.0e-12 ? 1.0 : std::sin (x) / x;
    auto bessel = [] (double v)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 40; ++k) { term *= (v * 0.5 / k) * (v * 0.5 / k); sum += term; }
        return sum;
    };
    const auto r = t / half;
    return fc * s * bessel (beta * std::sqrt (juce::jmax (0.0, 1.0 - r * r))) / bessel (beta);
}

/** Linear-phase polyphase oversampler with an integer latency (no fractional-delay
    compensation, so no phase error at the top of the band, and dry paths align exactly).
    Interface mirrors juce::dsp::Oversampling: processSamplesUp / processSamplesDown.
    Latency = taps - 1 base samples. Real-time safe after prepare(). */
class LinearOversampler
{
public:
    /** downShift: delay (in oversampled samples) that the processing between up and down adds;
        the decimation kernel is advanced by it so the total latency stays exactly taps - 1. */
    void prepare (int numChannels, int newFactor, int tapsPerPhase, int maxBlock, double fc = 1.0, double beta = 10.0, double downShift = 0.0)
    {
        channels = numChannels;
        factor = juce::jmax (1, newFactor);
        taps = juce::jmax (4, tapsPerPhase & ~1);
        const double half = taps * 0.5;

        upC.assign ((size_t) (factor * taps), 0.0f);
        for (int p = 0; p < factor; ++p)
        {
            double sum = 0.0;
            for (int j = 0; j < taps; ++j)
                sum += windowedSinc ((double) p / factor - (j - taps / 2 + 1), fc, half, beta);
            for (int j = 0; j < taps; ++j)
                upC[(size_t) (p * taps + j)] = (float) (windowedSinc ((double) p / factor - (j - taps / 2 + 1), fc, half, beta) / sum);
        }

        hiLen = factor * taps;
        downC.assign ((size_t) (hiLen - 1), 0.0f);
        double sum = 0.0;
        for (int q = 0; q < hiLen - 1; ++q)
            sum += windowedSinc ((hiLen / 2 - 1 - q - downShift) / factor, fc, half + downShift / factor, beta);
        for (int q = 0; q < hiLen - 1; ++q)
            downC[(size_t) q] = (float) (windowedSinc ((hiLen / 2 - 1 - q - downShift) / factor, fc, half + downShift / factor, beta) / sum);

        inHist.assign ((size_t) channels, std::vector<float> ((size_t) (2 * taps), 0.0f));
        hiHist.assign ((size_t) channels, std::vector<float> ((size_t) (2 * hiLen), 0.0f));
        inPos.assign ((size_t) channels, 0);
        hiPos.assign ((size_t) channels, 0);
        initProcessing (maxBlock);
    }

    void initProcessing (int maxBlock)
    {
        upBuffer.setSize (juce::jmax (1, channels), juce::jmax (1, maxBlock) * factor, false, true, true);
    }

    void reset()
    {
        for (auto& h : inHist) std::fill (h.begin(), h.end(), 0.0f);
        for (auto& h : hiHist) std::fill (h.begin(), h.end(), 0.0f);
        std::fill (inPos.begin(), inPos.end(), 0);
        std::fill (hiPos.begin(), hiPos.end(), 0);
    }

    int getOversamplingFactor() const noexcept { return factor; }
    int getLatencyInSamples() const noexcept   { return taps - 1; }

    juce::dsp::AudioBlock<float> processSamplesUp (const juce::dsp::AudioBlock<const float>& in) noexcept
    {
        const auto n = (int) in.getNumSamples();
        if (upBuffer.getNumSamples() < n * factor)   // host exceeded the announced block size
            upBuffer.setSize (channels, n * factor, false, false, true);
        const auto chs = juce::jmin (channels, (int) in.getNumChannels());
        for (int c = 0; c < chs; ++c)
        {
            auto& h = inHist[(size_t) c];
            auto& pos = inPos[(size_t) c];
            const auto* src = in.getChannelPointer ((size_t) c);
            auto* dst = upBuffer.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                h[(size_t) pos] = h[(size_t) (pos + taps)] = src[i];
                pos = (pos + 1) % taps;
                const float* x = h.data() + pos;   // oldest .. newest, contiguous
                for (int p = 0; p < factor; ++p)
                {
                    const float* k = upC.data() + p * taps;
                    float acc = 0.0f;
                    for (int j = 0; j < taps; ++j) acc += x[j] * k[j];
                    dst[i * factor + p] = acc;
                }
            }
        }
        return juce::dsp::AudioBlock<float> (upBuffer).getSubBlock (0, (size_t) (n * factor)).getSubsetChannelBlock (0, (size_t) chs);
    }

    juce::dsp::AudioBlock<float> processSamplesUp (const juce::dsp::AudioBlock<float>& in) noexcept
    {
        return processSamplesUp (juce::dsp::AudioBlock<const float> (in));
    }

    void processSamplesDown (juce::dsp::AudioBlock<float>& out) noexcept
    {
        const auto n = (int) out.getNumSamples();
        const auto chs = juce::jmin (channels, (int) out.getNumChannels());
        for (int c = 0; c < chs; ++c)
        {
            auto& h = hiHist[(size_t) c];
            auto& pos = hiPos[(size_t) c];
            const auto* src = upBuffer.getReadPointer (c);
            auto* dst = out.getChannelPointer ((size_t) c);
            for (int i = 0; i < n; ++i)
            {
                for (int p = 0; p < factor; ++p)
                {
                    h[(size_t) pos] = h[(size_t) (pos + hiLen)] = src[i * factor + p];
                    pos = (pos + 1) % hiLen;
                }
                const float* newest = h.data() + pos + hiLen - 1;
                float acc = 0.0f;
                for (int q = 0; q < hiLen - 1; ++q) acc += newest[-q] * downC[(size_t) q];
                dst[i] = acc;
            }
        }
    }

private:
    int channels = 0, factor = 1, taps = 32, hiLen = 32;
    std::vector<float> upC, downC;
    std::vector<std::vector<float>> inHist, hiHist;
    std::vector<int> inPos, hiPos;
    juce::AudioBuffer<float> upBuffer;
};

/** Per-sample inter-sample peak detector (8x polyphase sinc interpolation).
    push() returns the peak around the sample that is getDelay() samples old:
    max(|x|, interpolated peaks of the intervals on both sides). */
class TruePeakDetector
{
public:
    void prepare (int numChannels, int newFactor = 8, int newTaps = 32)
    {
        factor = newFactor;
        taps = newTaps;
        coeffs.assign ((size_t) (factor * taps), 0.0f);
        for (int p = 1; p < factor; ++p)
        {
            double sum = 0.0;
            for (int j = 0; j < taps; ++j) sum += windowedSinc ((double) p / factor - (j - taps / 2 + 1), detectorCutoff, taps * 0.5, 8.0);
            for (int j = 0; j < taps; ++j)
                coeffs[(size_t) (p * taps + j)] = (float) (windowedSinc ((double) p / factor - (j - taps / 2 + 1), detectorCutoff, taps * 0.5, 8.0) / sum);
        }
        hist.assign ((size_t) numChannels, std::vector<float> ((size_t) (2 * taps), 0.0f));
        pos.assign ((size_t) numChannels, 0);
        lastInterval.assign ((size_t) numChannels, 0.0f);
    }

    void reset()
    {
        for (auto& h : hist) std::fill (h.begin(), h.end(), 0.0f);
        std::fill (pos.begin(), pos.end(), 0);
        std::fill (lastInterval.begin(), lastInterval.end(), 0.0f);
    }

    /** Samples between the input and the sample the returned peak belongs to. */
    int getDelay() const noexcept { return taps / 2; }

    float push (int ch, float x) noexcept
    {
        auto& h = hist[(size_t) ch];
        auto& p = pos[(size_t) ch];
        h[(size_t) p] = h[(size_t) (p + taps)] = x;
        p = (p + 1) % taps;
        const float* w = h.data() + p;   // oldest .. newest
        // interval between samples a and a+1, a = newest - taps/2
        float interval = 0.0f;
        for (int ph = 1; ph < factor; ++ph)
        {
            const float* k = coeffs.data() + ph * taps;
            float acc = 0.0f;
            for (int j = 0; j < taps; ++j) acc += w[j] * k[j];
            interval = juce::jmax (interval, std::abs (acc));
        }
        const auto sampleA = std::abs (w[taps / 2 - 1]);
        const auto peak = juce::jmax (sampleA, interval, lastInterval[(size_t) ch]);
        lastInterval[(size_t) ch] = interval;
        return peak;
    }

    double detectorCutoff = 1.0;   // relative to Nyquist (ideal reconstruction)

private:
    int factor = 8, taps = 32;
    std::vector<float> coeffs, lastInterval;
    std::vector<std::vector<float>> hist;
    std::vector<int> pos;
};
} // namespace xalza
