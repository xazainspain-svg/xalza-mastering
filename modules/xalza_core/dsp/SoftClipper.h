#pragma once

namespace xalza
{
/** Soft-knee clipper. Linear below the knee, tanh-shaped above it, never exceeds the threshold.
    Continuous slope at the knee, so it adds harmonics only to the peaks it shaves.
    Run it oversampled to keep aliasing out of the audio band. */
struct SoftClipper
{
    float threshold = 1.0f;   // linear
    float knee = 0.3f;        // fraction of the threshold where the curve starts (0 = hard clip)

    float processSample (float x) const noexcept
    {
        const auto a = threshold * (1.0f - knee);
        const auto mag = std::abs (x);
        if (mag <= a)
            return x;
        const auto range = threshold - a;
        const auto y = range > 0.0f ? a + range * std::tanh ((mag - a) / range) : threshold;
        return std::copysign (y, x);
    }

    /** Antiderivative of processSample (for ADAA). */
    double antiderivative (double x) const noexcept
    {
        const double a = threshold * (1.0 - knee), mag = std::abs (x);
        if (mag <= a) return 0.5 * x * x;
        const double range = threshold - a;
        const double base = 0.5 * a * a + a * (mag - a);
        return range > 0.0 ? base + range * range * logCosh ((mag - a) / range) : base;
    }

    void process (const juce::dsp::AudioBlock<float>& block) const noexcept
    {
        for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
        {
            auto* d = block.getChannelPointer (ch);
            for (size_t i = 0; i < block.getNumSamples(); ++i)
                d[i] = processSample (d[i]);
        }
    }
};
} // namespace xalza
