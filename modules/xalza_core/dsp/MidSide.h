#pragma once

namespace xalza::midside
{
/** In place: L/R -> M/S with M = (L+R)/2, S = (L-R)/2. Needs at least 2 channels. */
inline void encode (const juce::dsp::AudioBlock<float>& block) noexcept
{
    if (block.getNumChannels() < 2) return;
    auto* l = block.getChannelPointer (0);
    auto* r = block.getChannelPointer (1);
    for (size_t i = 0; i < block.getNumSamples(); ++i)
    {
        const auto m = 0.5f * (l[i] + r[i]);
        r[i] = 0.5f * (l[i] - r[i]);
        l[i] = m;
    }
}

/** In place: M/S -> L/R (exact inverse of encode). */
inline void decode (const juce::dsp::AudioBlock<float>& block) noexcept
{
    if (block.getNumChannels() < 2) return;
    auto* m = block.getChannelPointer (0);
    auto* s = block.getChannelPointer (1);
    for (size_t i = 0; i < block.getNumSamples(); ++i)
    {
        const auto l = m[i] + s[i];
        s[i] = m[i] - s[i];
        m[i] = l;
    }
}
} // namespace xalza::midside
