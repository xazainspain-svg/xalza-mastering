// XAZA skin kit - audio side of the live scenes: a lock-free ring with the last input and output samples. It only copies, and only while an editor is open.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <memory>

namespace xazaui
{
class VisualTap
{
public:
    static constexpr int size = 1 << 16;
    std::atomic<int> viewers { 0 };
    juce::int64 written() const noexcept { return head.load (std::memory_order_acquire); }
    /** channel: 0 / 1 input, 2 / 3 output. */
    float read (int channel, juce::int64 at) const noexcept { return at < 0 ? 0.0f : ring[(size_t) channel][(size_t) (at & (size - 1))].load (std::memory_order_relaxed); }

    /** Put one at the top of processBlock: copies the input when created and the output when the block is done. */
    class Block
    {
    public:
        Block (VisualTap& t, const juce::AudioBuffer<float>& b) noexcept : tap (t), buffer (b), on (t.viewers.load (std::memory_order_relaxed) > 0) { if (on) copy (0); }
        ~Block() { if (on) { copy (2); tap.head.store (tap.head.load (std::memory_order_relaxed) + buffer.getNumSamples(), std::memory_order_release); } }
        Block (const Block&) = delete; Block& operator= (const Block&) = delete;
    private:
        void copy (int first) noexcept
        {
            const auto at = tap.head.load (std::memory_order_relaxed); const int n = buffer.getNumSamples(), chans = juce::jmin (2, buffer.getNumChannels());
            for (int c = 0; c < 2 && chans > 0; ++c)
            {
                const auto* s = buffer.getReadPointer (juce::jmin (c, chans - 1)); auto& r = tap.ring[(size_t) (first + c)];
                for (int i = juce::jmax (0, n - size); i < n; ++i) r[(size_t) ((at + i) & (size - 1))].store (s[i], std::memory_order_relaxed);
            }
        }
        VisualTap& tap; const juce::AudioBuffer<float>& buffer; const bool on;
    };

private:
    using Ring = std::unique_ptr<std::atomic<float>[]>;
    std::array<Ring, 4> ring { Ring (new std::atomic<float>[size] {}), Ring (new std::atomic<float>[size] {}), Ring (new std::atomic<float>[size] {}), Ring (new std::atomic<float>[size] {}) };
    std::atomic<juce::int64> head { 0 };
};
} // namespace xazaui
