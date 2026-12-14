#pragma once

namespace xalza
{
/** Lock-free single-producer / single-consumer tap that copies stereo audio from the audio thread
    to the UI. The audio thread only writes into a preallocated ring and bumps an atomic counter:
    no locks, no allocation, no latency added to the signal path.
    The reader takes the most recent N frames, or the frames written since its last read. */
class AudioTap
{
public:
    static constexpr int capacity = 1 << 15;   // ~0.7 s at 48 kHz, power of two

    AudioTap() { left.fill (0.0f); right.fill (0.0f); }

    /** Audio thread. Mono input is copied to both channels. Does nothing while disabled. */
    void push (const juce::AudioBuffer<float>& buffer) noexcept
    {
        if (! enabled.load (std::memory_order_relaxed))
            return;
        const auto n = buffer.getNumSamples();
        const auto* l = buffer.getReadPointer (0);
        const auto* r = buffer.getReadPointer (buffer.getNumChannels() > 1 ? 1 : 0);
        auto w = writeCount.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i, ++w)
        {
            const auto idx = (size_t) (w & (capacity - 1));
            left[idx] = l[i];
            right[idx] = r[i];
        }
        writeCount.store (w, std::memory_order_release);
    }

    /** Any thread: switch the tap on or off (off = audio thread skips the copy entirely). */
    void setEnabled (bool shouldBeEnabled) noexcept { enabled.store (shouldBeEnabled); }
    bool isEnabled() const noexcept                  { return enabled.load(); }
    void setSampleRate (double sr) noexcept          { sampleRate.store (sr); }
    double getSampleRate() const noexcept            { return sampleRate.load(); }

    /** UI thread: copies the latest numFrames (oldest first). */
    void readLatest (float* l, float* r, int numFrames) const noexcept
    {
        jassert (numFrames <= capacity / 2);
        const auto end = writeCount.load (std::memory_order_acquire);
        for (int i = 0; i < numFrames; ++i)
        {
            const auto idx = (size_t) ((end - (uint64_t) numFrames + (uint64_t) i) & (capacity - 1));
            l[i] = left[idx];
            r[i] = right[idx];
        }
    }

    /** UI thread: total frames written so far (a position to read both taps of a plugin in step). */
    uint64_t position() const noexcept { return writeCount.load (std::memory_order_acquire); }

    /** UI thread: copies numFrames ending at an absolute position (oldest first). */
    void readEndingAt (float* l, float* r, int numFrames, uint64_t end) const noexcept
    {
        jassert (numFrames <= capacity / 2);
        for (int i = 0; i < numFrames; ++i)
        {
            const auto idx = (size_t) ((end - (uint64_t) numFrames + (uint64_t) i) & (capacity - 1));
            l[i] = left[idx];
            r[i] = right[idx];
        }
    }

    /** UI thread: copies frames written since the previous call (up to maxFrames, newest kept).
        Returns how many frames were copied. */
    int readNew (float* l, float* r, int maxFrames) noexcept
    {
        const auto end = writeCount.load (std::memory_order_acquire);
        auto available = (int) juce::jmin<uint64_t> (end - readCount, (uint64_t) juce::jmin (maxFrames, capacity / 2));
        readCount = end;
        const auto start = end - (uint64_t) available;
        for (int i = 0; i < available; ++i)
        {
            const auto idx = (size_t) ((start + (uint64_t) i) & (capacity - 1));
            l[i] = left[idx];
            r[i] = right[idx];
        }
        return available;
    }

private:
    std::array<float, capacity> left, right;
    std::atomic<uint64_t> writeCount { 0 };
    uint64_t readCount = 0;
    std::atomic<bool> enabled { true };
    std::atomic<double> sampleRate { 48000.0 };
};
} // namespace xalza
