#pragma once

namespace xalza
{
/** Everything the visual engine knows about the music, refreshed once per UI frame. */
struct AudioFeatures
{
    enum Band { sub, bass, lowMid, mid, highMid, high, numBands };

    std::array<float, numBands> bands {};       // 0..1, auto-ranged energy per band
    std::array<float, numBands> bandsFast {};   // same, fast envelope (for impulses)
    float rms = 0, peak = 0, rmsDb = -100, peakDb = -100;
    float envelope = 0;                         // 0..1 amplitude envelope
    float flux = 0;                             // spectral flux (normalised)
    float transient = 0;                        // 1 on an onset, decays
    bool onset = false;                         // true on the frame an onset was detected
    float centroidHz = 0, centroid = 0;         // centroid in Hz and 0..1 (log 20 Hz..20 kHz)
    float correlation = 1;                      // -1..+1 (fast, for visuals)
    // metering (IEC 60268-17 style): 300 ms exponential integration on every new sample
    float rmsMeterDb = -100;                    // RMS of L+R power, sine-referenced (sine peak 0 dBFS = -3.01 dB RMS)
    float correlationMeter = 1;                 // -1..+1, 300 ms integration
    float width = 0;                            // side / (mid + side) energy, 0..1
    float balance = 0;                          // -1 (left) .. +1 (right)
    float bpm = 0;                              // estimated tempo, 0 if unknown
    float beatPhase = 0;                        // 0..1 position inside the current beat
    float time = 0;                             // seconds since start (UI clock)
};

/** UI-thread analysis of an AudioTap: FFT spectrum, bands, dynamics, onsets, tempo, stereo image.
    Allocates only in prepare(). */
class SignalAnalyzer
{
public:
    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder, numBins = fftSize / 2;

    SignalAnalyzer();

    /** Pull fresh audio from the tap and update the features. dt = seconds since the last call. */
    void update (AudioTap& tap, float dt);

    /** Same, from raw buffers (used by tests). */
    void analyse (const float* l, const float* r, int numFrames, int numNewFrames, double sampleRate, float dt);

    const AudioFeatures& features() const noexcept          { return f; }
    /** Smoothed magnitude spectrum in dB (numBins values, bin k = k * sr / fftSize). Sine-calibrated:
        each bin shows the power of its Hann main lobe (k-2..k+2), so a sine reads its peak level
        within 0.05 dB wherever it falls between bins (no scalloping). */
    const std::vector<float>& spectrumDb() const noexcept   { return specDb; }
    /** The latest fftSize frames (oldest first), for scopes and XY plots. */
    const std::vector<float>& left() const noexcept         { return bufL; }
    const std::vector<float>& right() const noexcept        { return bufR; }
    double sampleRate() const noexcept                      { return sr; }

    float sensitivity = 1.0f;   // input gain for the visual reaction (not the audio)

private:
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> bufL, bufR, newL, newR, fftData, mag, prevMag, specDb;
    std::array<float, AudioFeatures::numBands> bandMax {};
    double sr = 48000.0;
    AudioFeatures f;
    double msL = 0, msR = 0, msLR = 0;          // 300 ms integrators for the meters
    float fluxAvg = 0.0f, fluxMax = 1.0e-6f, lowFluxAvg = 0.0f, lowFluxMax = 1.0e-6f, sinceBeat = 10.0f, sinceOnset = 10.0f, beatInterval = 0.0f, lastOnsetTime = -10.0f;
};
} // namespace xalza
