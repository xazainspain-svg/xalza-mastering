#pragma once

namespace xalza
{
/** Host bypass that keeps the plugin's latency and never clicks.
    The input of every block is kept in a ring; while bypassed (or fading) the output is the input
    delayed by the plugin's current latency, crossfaded with the processed signal over 20 ms. The
    plugin keeps processing underneath, so its state stays warm and its latency never changes:
    the host's delay compensation stays valid and toggling the bypass is seamless. */
class HostBypass
{
public:
    void prepare (double sampleRate, int maxBlock, int numChannels)
    {
        auto size = 1;
        while (size < (int) (sampleRate * 0.5) + maxBlock) size <<= 1;   // any latency up to 0.5 s
        ring.setSize (juce::jmax (1, numChannels), size);
        ring.clear();
        mask = size - 1;
        writePos = 0;
        step = 1.0f / (0.02f * (float) sampleRate);
        mix = target;
    }

    void setBypassed (bool b) noexcept         { target = b ? 1.0f : 0.0f; }
    bool isActive() const noexcept             { return mix > 0.0f || target > 0.0f; }
    bool isFullyBypassed() const noexcept      { return mix >= 1.0f && target >= 1.0f; }

    /** Call with the block's input, before it is processed. */
    void pushInput (const juce::AudioBuffer<float>& in) noexcept
    {
        const auto n = in.getNumSamples(), size = ring.getNumSamples();
        if (in.getNumChannels() == 0 || n > size) return;   // nothing to keep (or a block larger than 0.5 s)
        for (int c = 0; c < ring.getNumChannels(); ++c)
        {
            const auto* src = in.getReadPointer (juce::jmin (c, in.getNumChannels() - 1));
            auto* dst = ring.getWritePointer (c);
            const auto first = juce::jmin (n, size - writePos);
            std::copy (src, src + first, dst + writePos);
            std::copy (src + first, src + n, dst);
        }
        blockStart = writePos;
        writePos = (writePos + n) & mask;
    }

    /** Call with the processed block: blends in the delayed input while bypassed or fading. */
    void apply (juce::AudioBuffer<float>& out, int latencySamples) noexcept
    {
        if (! isActive() || out.getNumSamples() > ring.getNumSamples()) return;
        const auto n = out.getNumSamples(), chs = juce::jmin (out.getNumChannels(), ring.getNumChannels());
        const auto lat = juce::jlimit (0, mask - n, latencySamples);
        float m = mix;
        for (int i = 0; i < n; ++i)
        {
            m = target > m ? juce::jmin (target, m + step) : juce::jmax (target, m - step);
            const auto r = (blockStart + i - lat) & mask;
            for (int c = 0; c < chs; ++c)
            {
                auto* d = out.getWritePointer (c);
                d[i] += (ring.getSample (c, r) - d[i]) * m;
            }
        }
        mix = m;
    }

private:
    juce::AudioBuffer<float> ring;
    int mask = 0, writePos = 0, blockStart = 0;
    float mix = 0.0f, target = 0.0f, step = 0.001f;
};
} // namespace xalza
