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
            {
                BiquadCoeffs m;
                if (matchedPeak (fs, hz, q, gainDb, m)) return m;
                b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A;
                a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A; break;
            }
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

    /** Bell matched to the analog prototype H(s) = (s^2 + s A/Q + 1) / (s^2 + s/(A Q) + 1)
        (Vicanek-style): impulse-invariant poles, numerator fitted to the analog magnitude at DC,
        at the centre frequency and at Nyquist. Removes most of the bilinear "cramping" near
        Nyquist at zero latency. Cuts are designed as the inverse of the matching boost
        (so a cut and a boost of the same band cancel exactly). Returns false if ill-conditioned. */
    static bool matchedPeak (double fs, double hz, double q, double gainDb, BiquadCoeffs& out)
    {
        if (std::abs (gainDb) < 1.0e-6) { out = {}; return true; }
        const auto A = std::pow (10.0, std::abs (gainDb) / 40.0);
        const auto w0 = juce::MathConstants<double>::twoPi * hz / fs;
        const auto z = 1.0 / (2.0 * A * q);
        const auto a1 = z <= 1.0 ? -2.0 * std::exp (-z * w0) * std::cos (std::sqrt (1.0 - z * z) * w0)
                                 : -2.0 * std::exp (-z * w0) * std::cosh (std::sqrt (z * z - 1.0) * w0);
        const auto a2 = std::exp (-2.0 * z * w0);
        const auto A0 = (1 + a1 + a2) * (1 + a1 + a2), A1 = (1 - a1 + a2) * (1 - a1 + a2), A2 = -4.0 * a2;
        const auto p1 = std::sin (w0 * 0.5) * std::sin (w0 * 0.5), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
        auto analog2 = [&] (double W)   // |H(jW)|^2, W relative to the centre
        {
            const auto u = 1.0 - W * W;
            return (u * u + (W * A / q) * (W * A / q)) / (u * u + (W / (A * q)) * (W / (A * q)));
        };
        const auto B0 = A0, B1 = A1 * analog2 (fs * 0.5 / hz);
        const auto B2 = (A * A * A * A * (A0 * p0 + A1 * p1 + A2 * p2) - B0 * p0 - B1 * p1) / p2;
        const auto W0 = std::sqrt (B0), W1 = std::sqrt (B1), S = 0.5 * (W0 + W1), D = S * S + B2;
        if (! (D >= 0.0) || ! std::isfinite (B2)) return false;
        const auto b0 = 0.5 * (S + std::sqrt (D)), b1 = 0.5 * (W0 - W1), b2 = S - b0;
        if (! (b0 > 1.0e-12)) return false;
        if (gainDb > 0.0) out = { b0, b1, b2, a1, a2 };
        else              out = { 1.0 / b0, a1 / b0, a2 / b0, b1 / b0, b2 / b0 };   // inverse of the boost
        // the inverse is stable only if the boost's zeros are inside the unit circle
        const auto disc = out.a1 * out.a1 - 4.0 * out.a2;
        const auto rMax = disc >= 0.0 ? 0.5 * (std::abs (out.a1) + std::sqrt (disc)) : std::sqrt (std::abs (out.a2));
        return rMax < 0.9999;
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
