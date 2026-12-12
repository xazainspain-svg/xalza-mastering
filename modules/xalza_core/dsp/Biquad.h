#pragma once

namespace xalza
{
/** RBJ cookbook biquad coefficients (double precision) with an exact magnitude response,
    so the UI can draw the curve without touching the audio thread. */
struct BiquadCoeffs
{
    enum Type { peak, lowShelf, highShelf, highPass, lowPass, bandPass, notch };

    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    static BiquadCoeffs make (Type type, double fs, double hz, double q, double gainDb)
    {
        hz = juce::jlimit (10.0, fs * 0.49, hz);
        q = juce::jmax (0.05, q);
        const auto A = std::pow (10.0, gainDb / 40.0);
        const auto w = juce::MathConstants<double>::twoPi * hz / fs;
        const auto cw = std::cos (w), sw = std::sin (w);
        const auto alpha = sw / (2.0 * q);
        double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
        switch (type)
        {
            case peak:
                b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A;
                a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A; break;
            case lowShelf:
            {
                const auto s = 2 * std::sqrt (A) * alpha;
                b0 = A * ((A + 1) - (A - 1) * cw + s); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - s);
                a0 = (A + 1) + (A - 1) * cw + s; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - s; break;
            }
            case highShelf:
            {
                const auto s = 2 * std::sqrt (A) * alpha;
                b0 = A * ((A + 1) + (A - 1) * cw + s); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - s);
                a0 = (A + 1) - (A - 1) * cw + s; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - s; break;
            }
            case highPass:
                b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = (1 + cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case lowPass:
                b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = (1 - cw) / 2; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case bandPass:
                b0 = alpha; b1 = 0; b2 = -alpha; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case notch:
                b0 = 1; b1 = -2 * cw; b2 = 1; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
        }
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }

    double magnitudeDb (double hz, double fs) const noexcept
    {
        const auto w = juce::MathConstants<double>::twoPi * hz / fs;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
        const auto h = (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
        return 20.0 * std::log10 (std::max (1.0e-12, std::abs (h)));
    }
};

/** Multichannel transposed direct form II biquad. */
class Biquad
{
public:
    static constexpr int maxChannels = 8;
    void setCoeffs (const BiquadCoeffs& c) noexcept { k = c; }
    const BiquadCoeffs& coeffs() const noexcept      { return k; }
    void reset() noexcept                            { for (auto& s : st) s = {}; }

    float process (int ch, float x) noexcept
    {
        auto& s = st[(size_t) ch];
        const auto y = k.b0 * x + s[0];
        s[0] = k.b1 * x - k.a1 * y + s[1];
        s[1] = k.b2 * x - k.a2 * y;
        return (float) y;
    }

    void process (const juce::dsp::AudioBlock<float>& block) noexcept
    {
        for (size_t ch = 0; ch < juce::jmin (block.getNumChannels(), (size_t) maxChannels); ++ch)
        {
            auto* d = block.getChannelPointer (ch);
            for (size_t i = 0; i < block.getNumSamples(); ++i)
                d[i] = process ((int) ch, d[i]);
        }
    }

private:
    BiquadCoeffs k;
    std::array<std::array<double, 2>, maxChannels> st {};
};
} // namespace xalza

namespace xalza
{
/** First-order DC blocker (2 Hz by default): ~1 degree of phase at 100 Hz, far less than a biquad high-pass. */
struct DcBlocker
{
    void prepare (double sampleRate, int channels, double hz = 2.0)
    {
        r = (float) (1.0 - juce::MathConstants<double>::twoPi * hz / sampleRate);
        x1.assign ((size_t) channels, 0.0f);
        y1.assign ((size_t) channels, 0.0f);
    }
    float process (int ch, float x) noexcept
    {
        const auto y = x - x1[(size_t) ch] + r * y1[(size_t) ch];
        x1[(size_t) ch] = x;
        y1[(size_t) ch] = y;
        return y;
    }
    float r = 0.9999f;
    std::vector<float> x1, y1;
};
} // namespace xalza
