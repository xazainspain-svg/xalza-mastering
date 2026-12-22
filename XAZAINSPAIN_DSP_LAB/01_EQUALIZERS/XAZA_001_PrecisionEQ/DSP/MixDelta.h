// XAZA PRECISION EQ - global MIX and DELTA (listen to what the EQ changes). JUCE-free.
// out = dry + mix * (wet - dry) - delta * dry, with dry aligned to the processed path (same latency).
// delta = 1, mix = 1: out = wet - dry (only the change). mix = 1, delta = 0 (not smoothing): wet untouched (bit-exact).
#pragma once
#include <xazadsp/XazaDSP.h>

namespace xaza::eq
{
inline void applyMixDelta (float* wet, const float* dry, int n, xaza::dsp::LinearSmoother& mix, xaza::dsp::LinearSmoother& delta) noexcept
{
    if (! mix.isSmoothing() && ! delta.isSmoothing() && mix.getCurrent() >= 1.0 && delta.getCurrent() <= 0.0) return;
    for (int i = 0; i < n; ++i)
    {
        const double m = mix.next(), d = delta.next(), x = dry[i];
        wet[i] = (float) (x + m * ((double) wet[i] - x) - d * x);
    }
}
} // namespace xaza::eq
