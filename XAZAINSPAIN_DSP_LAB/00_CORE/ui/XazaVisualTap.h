// XAZA skin kit - audio side of the live scenes: a lock-free ring with the last input and output samples. It only copies, and only while an editor is open.
// It also holds the take of the assistant (XazaAssist.h): a few seconds of the input, recorded once when the user asks for it.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace xazaui
{
/** A few seconds of everything that enters the plug-in (main input and sidechain). The message thread arms it, the audio thread fills it. */
class Take
{
public:
    enum State { Idle, Waiting, Recording, Full };
    std::atomic<int> state { Idle }, got { 0 };
    /** noiseLevel > 0: while it records, the output is pink noise of about that RMS amplitude, for measuring a room with a microphone. */
    void arm (int samples, int channels, float noiseLevel = 0.0f)
    {
        std::vector<std::vector<float>> fresh ((size_t) juce::jlimit (1, 4, channels), std::vector<float> ((size_t) samples, 0.0f));
        const juce::SpinLock::ScopedLockType hold (lock);
        std::swap (data, fresh); got = 0; noise = noiseLevel; for (auto& p : pink) p = 0.0f; state = noise > 0.0f ? Recording : Waiting;
    }
    void finish() { const juce::SpinLock::ScopedLockType hold (lock); state = got.load() > 0 ? Full : Idle; }
    void cancel() { const juce::SpinLock::ScopedLockType hold (lock); state = Idle; }
    /** Only when Full. */
    const std::vector<std::vector<float>>& samples() const { return data; }

private:
    friend class VisualTap;
    void push (const juce::AudioBuffer<float>& b) noexcept
    {
        const int now = state.load (std::memory_order_relaxed);
        if (now != Waiting && now != Recording) return;
        const juce::SpinLock::ScopedTryLockType hold (lock);
        if (! hold.isLocked() || data.empty()) return;
        const int n = b.getNumSamples(), chans = b.getNumChannels();
        if (now == Waiting)   // the take starts with the music, not with the silence before it
        {
            float p = 0.0f; for (int c = 0; c < juce::jmin (2, chans); ++c) p = juce::jmax (p, b.getMagnitude (c, 0, n));
            if (p < 0.001f) return;
            state = Recording;
        }
        const int at = got.load (std::memory_order_relaxed), count = juce::jmin (n, (int) data[0].size() - at);
        if (chans > 0 && count > 0)
            for (size_t c = 0; c < data.size(); ++c)
                if ((int) c < chans) std::copy_n (b.getReadPointer ((int) c), count, data[c].begin() + at);
        got = at + count;
        if (got.load() >= (int) data[0].size()) state = Full;
    }
    void speak (juce::AudioBuffer<float>& b) noexcept
    {
        if (state.load (std::memory_order_relaxed) != Recording || noise <= 0.0f) return;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float w = random.nextFloat() * 2.0f - 1.0f;   // white to pink, Paul Kellet's filter
            pink[0] = 0.99765f * pink[0] + w * 0.0990460f; pink[1] = 0.96300f * pink[1] + w * 0.2965164f; pink[2] = 0.57000f * pink[2] + w * 1.0526913f;
            const float v = juce::jlimit (-0.5f, 0.5f, noise * 0.58f * (pink[0] + pink[1] + pink[2] + w * 0.1848f));
            for (int c = 0; c < b.getNumChannels(); ++c) b.setSample (c, i, v);
        }
    }
    juce::SpinLock lock; std::vector<std::vector<float>> data; float noise = 0.0f, pink[3] {}; juce::Random random;
};

class VisualTap
{
public:
    static constexpr int size = 1 << 16;
    std::atomic<int> viewers { 0 };
    Take take;
    juce::int64 written() const noexcept { return head.load (std::memory_order_acquire); }
    /** channel: 0 / 1 input, 2 / 3 output. */
    float read (int channel, juce::int64 at) const noexcept { return at < 0 ? 0.0f : ring[(size_t) channel][(size_t) (at & (size - 1))].load (std::memory_order_relaxed); }

    /** Put one at the top of processBlock: copies the input when created and the output when the block is done. */
    class Block
    {
    public:
        Block (VisualTap& t, juce::AudioBuffer<float>& b) noexcept : tap (t), buffer (b), on (t.viewers.load (std::memory_order_relaxed) > 0) { tap.take.push (b); if (on) copy (0); }
        ~Block() { tap.take.speak (buffer); if (on) { copy (2); tap.head.store (tap.head.load (std::memory_order_relaxed) + buffer.getNumSamples(), std::memory_order_release); } }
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
        VisualTap& tap; juce::AudioBuffer<float>& buffer; const bool on;
    };

private:
    using Ring = std::unique_ptr<std::atomic<float>[]>;
    std::array<Ring, 4> ring { Ring (new std::atomic<float>[size] {}), Ring (new std::atomic<float>[size] {}), Ring (new std::atomic<float>[size] {}), Ring (new std::atomic<float>[size] {}) };
    std::atomic<juce::int64> head { 0 };
};
} // namespace xazaui
