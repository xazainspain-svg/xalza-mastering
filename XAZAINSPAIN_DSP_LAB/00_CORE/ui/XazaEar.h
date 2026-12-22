// XAZA assistant kit - what the assistants can hear: levels, loudness, spectrum, resonances, hits, tempo, pitch, stereo and added distortion.
// Plain offline measurements on a captured take. Never used on the audio thread.
#pragma once
#include <juce_core/juce_core.h>
#include "xazadsp/XazaDSP.h"
#include <algorithm>
#include <array>
#include <vector>

namespace xaza::ear
{
using juce::String;
inline double db (double power) { return 10.0 * std::log10 (std::max (power, 1.0e-14)); }

struct Sound
{
    std::array<std::vector<float>, 2> ch; double rate = 48000.0;
    int size() const { return (int) ch[0].size(); }
    double seconds() const { return size() / rate; }
    Sound cut (int from, int count) const
    {
        Sound s; s.rate = rate; from = std::clamp (from, 0, size()); count = std::clamp (count, 0, size() - from);
        for (size_t c = 0; c < 2; ++c) s.ch[c].assign (ch[c].begin() + from, ch[c].begin() + from + count);
        return s;
    }
    template <class F> Sound map (F&& f) const { Sound s = *this; for (size_t i = 0; i < ch[0].size(); ++i) { const auto p = f (ch[0][i], ch[1][i]); s.ch[0][i] = p.first; s.ch[1][i] = p.second; } return s; }
    Sound mid() const { return map ([] (float l, float r) { const float m = 0.5f * (l + r); return std::pair (m, m); }); }
    Sound side() const { return map ([] (float l, float r) { const float m = 0.5f * (l - r); return std::pair (m, m); }); }
    Sound left() const { return map ([] (float l, float) { return std::pair (l, l); }); }
    Sound right() const { return map ([] (float, float r) { return std::pair (r, r); }); }
    Sound gained (double decibels) const { const float g = (float) std::pow (10.0, decibels / 20.0); return map ([g] (float l, float r) { return std::pair (l * g, r * g); }); }
};

// ------------------------------------------------------------------------------------------------ levels
inline double rms (const Sound& s) { double e = 0; for (const auto& c : s.ch) for (float v : c) e += (double) v * v; return db (e / std::max (1, 2 * s.size())); }
inline double peak (const Sound& s) { float p = 0; for (const auto& c : s.ch) for (float v : c) p = std::max (p, std::abs (v)); return 20.0 * std::log10 (std::max (p, 1.0e-7f)); }
inline double crest (const Sound& s) { return peak (s) - rms (s); }
inline double truePeak (const Sound& s) { dsp::TruePeakDetector d; d.prepare (s.rate, 2); for (int c = 0; c < 2; ++c) for (float v : s.ch[(size_t) c]) d.process (c, v); return d.getMaxTruePeakDb(); }
inline double loudness (const Sound& s) { dsp::LoudnessMeter m; m.prepare (s.rate, 2); const float* p[2] = { s.ch[0].data(), s.ch[1].data() }; m.process (p, s.size()); return m.getIntegrated(); }

/** RMS level (dB) of every frame. */
inline std::vector<double> frames (const Sound& s, double ms)
{
    const int n = std::max (1, (int) (s.rate * ms * 0.001)); std::vector<double> v;
    for (int at = 0; at + n <= s.size(); at += n) { double e = 0; for (const auto& c : s.ch) for (int i = 0; i < n; ++i) e += (double) c[(size_t) (at + i)] * c[(size_t) (at + i)]; v.push_back (db (e / (2.0 * n))); }
    return v;
}
inline double percentile (std::vector<double> v, double q) { if (v.empty()) return -140.0; std::sort (v.begin(), v.end()); const double x = std::clamp (q, 0.0, 1.0) * (double) (v.size() - 1); const auto i = (size_t) x; return i + 1 < v.size() ? v[i] + (x - (double) i) * (v[i + 1] - v[i]) : v[i]; }
/** Frames that hold music: not more than "under" dB below the loud ones. */
inline std::vector<double> sounding (const std::vector<double>& v, double under = 30.0) { const double top = percentile (v, 0.95); std::vector<double> o; for (double x : v) if (x > top - under && x > -80.0) o.push_back (x); return o; }
/** Distance between loud and soft moments (10 % .. 95 %). */
inline double spread (const Sound& s, double ms = 50.0) { const auto v = sounding (frames (s, ms)); return percentile (v, 0.95) - percentile (v, 0.10); }
inline double noiseFloor (const Sound& s) { return percentile (frames (s, 30.0), 0.05); }

/** How much a compressor turns down: mean over the loud third and the deepest 3 %. "unity" is its gain when it does nothing. */
struct Grip { double mean = 0, deep = 0; };
inline Grip grip (const Sound& in, const Sound& out, double unity = 0.0)
{
    const auto a = frames (in, 10.0), b = frames (out, 10.0); const double loud = percentile (a, 0.67); std::vector<double> r;
    for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) if (a[i] >= loud && a[i] > -70.0) r.push_back (a[i] + unity - b[i]);
    double m = 0; for (double x : r) m += x;
    return r.empty() ? Grip {} : Grip { m / (double) r.size(), percentile (r, 0.97) };
}

// ------------------------------------------------------------------------------------------------ frequency
struct Spectrum
{
    std::vector<double> power; double hz = 1.0;   // mean power per bin, a sine of amplitude 1 adds up to 0 dB
    double sum (double f0, double f1) const { double e = 0; for (int i = std::max (1, (int) std::ceil (f0 / hz)); i < (int) power.size() && i * hz < f1; ++i) e += power[(size_t) i]; return e; }
    double level (double f0, double f1) const { return db (sum (f0, f1)); }
    double around (double f, double octaves = 1.0 / 3.0) const { const double r = std::pow (2.0, 0.5 * octaves); return level (std::min (f / r, f - 0.75 * hz), std::max (f * r, f + 0.75 * hz)); }
    double total() const { return level (15.0, 24000.0); }
    /** Frequency below which the given share of the energy lies. */
    double edge (double share) const { const double all = sum (10.0, 24000.0); double e = 0; for (size_t i = (size_t) std::max (1.0, 10.0 / hz); i < power.size(); ++i) { e += power[i]; if (e >= share * all) return (double) i * hz; } return 20000.0; }
};
inline Spectrum spectrum (const Sound& s, int order = 13)
{
    const int n = 1 << order; dsp::Fft fft; fft.prepare (n); std::vector<dsp::Fft::Complex> x ((size_t) n); Spectrum r; r.hz = s.rate / n; r.power.assign ((size_t) n / 2, 0.0);
    std::vector<double> w ((size_t) n); double norm = 0; for (int i = 0; i < n; ++i) { w[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * dsp::pi * i / n); norm += w[(size_t) i] * w[(size_t) i]; }
    int count = 0;
    for (int at = 0; at == 0 || at + n <= s.size(); at += n / 2, ++count)
    {
        for (int i = 0; i < n; ++i) { const auto k = (size_t) (at + i); const bool ok = at + i < s.size(); x[(size_t) i] = { ok ? s.ch[0][k] * w[(size_t) i] : 0.0, ok ? s.ch[1][k] * w[(size_t) i] : 0.0 }; }   // L + jR: |X(k)|2 + |X(-k)|2 = 2 (|L|2 + |R|2)
        fft.forward (x.data());
        for (int i = 1; i < n / 2; ++i) r.power[(size_t) i] += std::norm (x[(size_t) i]) + std::norm (x[(size_t) (n - i)]);
    }
    for (auto& p : r.power) p /= (double) count * norm * n;
    return r;
}
/** Band filter (4th order each side); 0 leaves that side open. */
inline Sound band (const Sound& s, double f0, double f1)
{
    Sound o = s;
    auto pass = [&] (double f, bool high) { if (f <= 0.0 || f >= 0.47 * s.rate) return; for (double q : { 0.54119610, 1.30656296 }) for (auto& c : o.ch)
    {
        const double w = 2.0 * dsp::pi * f / s.rate, cs = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al, b1 = high ? -(1.0 + cs) : 1.0 - cs, b0 = 0.5 * std::abs (b1); double z1 = 0, z2 = 0;
        for (auto& v : c) { const double y = b0 / a0 * v + z1; z1 = b1 / a0 * v - (-2.0 * cs / a0) * y + z2; z2 = b0 / a0 * v - (1.0 - al) / a0 * y; v = (float) y; }
    } };
    pass (f0, true); pass (f1, false); return o;
}
/** Narrow build-ups: a spectrum smoothed to 1/12 octave against one smoothed to 1 1/3 octaves. Strongest first. */
struct Bump { double hz, excess, q; };
inline std::vector<Bump> bumps (const Spectrum& s, double lo, double hi, double least, int most)
{
    std::vector<double> f, fine, wide; for (double x = lo; x <= hi; x *= std::pow (2.0, 1.0 / 24.0)) { f.push_back (x); fine.push_back (s.around (x, 1.0 / 12.0) + db (16.0)); wide.push_back (0.5 * (s.around (x / 1.41, 1.0) + s.around (x * 1.41, 1.0)) + db (4.0 / 3.0)); }
    std::vector<Bump> all;
    for (size_t i = 1; i + 1 < f.size(); ++i)
        if (fine[i] >= fine[i - 1] && fine[i] > fine[i + 1] && fine[i] - wide[i] > least && fine[i] > s.total() - 45.0)
        {
            size_t a = i, b = i; while (a > 0 && fine[a] > fine[i] - 3.0) --a; while (b + 1 < f.size() && fine[b] > fine[i] - 3.0) ++b;
            all.push_back ({ f[i], fine[i] - wide[i], std::clamp (f[i] / std::max (1.0, f[b] - f[a]), 1.0, 12.0) });
        }
    std::sort (all.begin(), all.end(), [] (const Bump& a, const Bump& b) { return a.excess > b.excess; }); std::vector<Bump> r;
    for (const auto& b : all) { bool apart = true; for (const auto& o : r) apart = apart && std::abs (std::log2 (b.hz / o.hz)) > 0.4; if (apart && (int) r.size() < most) r.push_back (b); }
    return r;
}
/** Level of a zone against a typical finished mix (about -4.5 dB per octave from 100 Hz up, flat below; working assumption, not a standard), aligned over 60 Hz .. 12 kHz. */
inline double typical (double f) { return f < 100.0 ? 0.0 : -4.5 * std::log2 (f / 100.0); }
struct Balance
{
    explicit Balance (const Spectrum& sp) : s (sp) { double m = 0; int n = 0; for (double f = 60.0; f <= 12000.0; f *= 1.2599, ++n) m += raw (f); mean = m / n; }
    double raw (double f) const { return s.around (f, 1.0 / 3.0) - db (f / 100.0) - typical (f); }   // density: third-octave level minus its width
    /** dB over (+) or under (-) the typical curve, averaged over a zone. */
    double at (double f0, double f1) const { double m = 0; int n = 0; for (double f = f0; f <= f1 * 1.001; f *= 1.2599, ++n) m += raw (f); return n > 0 ? m / n - mean : 0.0; }
    const Spectrum& s; double mean = 0;
};

// ------------------------------------------------------------------------------------------------ time
/** Onset strength, one value every 10 ms. */
inline std::vector<double> flux (const Sound& s)
{
    std::vector<double> sum; for (const auto& r : { std::pair (0.0, 180.0), std::pair (180.0, 2500.0), std::pair (2500.0, 0.0) })
    {
        const auto e = frames (band (s, r.first, r.second), 10.0); const double floor = percentile (e, 0.95) - 40.0; sum.resize (e.size(), 0.0);
        for (size_t i = 2; i < e.size(); ++i) sum[i] += std::max (0.0, std::max (e[i], floor) - std::max (std::max (e[i - 1], e[i - 2]), floor));
    }
    return sum;
}
/** Moments (seconds) where something starts. */
inline std::vector<double> hits (const Sound& s, double least = 9.0)
{
    const auto f = flux (s); std::vector<double> t; for (size_t i = 1; i + 1 < f.size(); ++i) if (f[i] > least && f[i] >= f[i - 1] && f[i] >= f[i + 1] && (t.empty() || (double) i * 0.01 - t.back() > 0.07)) t.push_back ((double) i * 0.01);
    return t;
}
inline double gapBetween (const std::vector<double>& t) { std::vector<double> d; for (size_t i = 1; i < t.size(); ++i) d.push_back (t[i] - t[i - 1]); return d.empty() ? 0.0 : percentile (d, 0.5); }
/** Beats per minute (70 .. 180) from the self-similarity of the onsets; 0 when there is no steady beat. */
inline double tempo (const Sound& s)
{
    auto f = flux (s); if (f.size() < 300) return 0.0; double m = 0; for (double v : f) m += v; m /= (double) f.size(); double e = 0; for (auto& v : f) { v = std::min (v, 40.0) - m; e += v * v; } if (e < 1.0) return 0.0;
    auto similar = [&] (double lag) { double r = 0; const int k = (int) lag; const double t = lag - k; for (size_t i = 0; i + (size_t) k + 1 < f.size(); ++i) r += f[i] * ((1 - t) * f[i + (size_t) k] + t * f[i + (size_t) k + 1]); return r / e; };
    double best = 0, bpm = 0;
    for (double b = 70.0; b <= 180.0; b += 0.25) { const double lag = 6000.0 / b; const double v = (similar (lag) + similar (2.0 * lag) + 0.7 * similar (4.0 * lag)) * std::exp (-0.5 * std::pow (std::log2 (b / 115.0) / 0.8, 2.0)); if (v > best) { best = v; bpm = b; } }
    return best > 0.35 ? bpm : 0.0;
}
/** Seconds for the sound to fall by 60 dB after its hits: slope between 4 and 28 dB under every hit, median of the falls; 0 = nothing falls freely. */
inline double decayTime (const Sound& s)
{
    const auto raw = frames (s, 10.0); std::vector<double> e (raw.size()), t; if (raw.size() < 40) return 0.0;
    for (size_t i = 0; i < e.size(); ++i) { double p = 0; int n = 0; for (size_t k = i > 1 ? i - 2 : 0; k <= i + 2 && k < raw.size(); ++k, ++n) p += std::pow (10.0, raw[k] / 10.0); e[i] = db (p / n); }
    const double top = percentile (e, 0.97);
    for (size_t i = 0; i < e.size();)
    {
        if (e[i] < top - 20.0) { ++i; continue; }
        size_t peakAt = i, low = i, j = i + 1;   // follow the fall until it rises again
        for (; j < e.size() && e[j] < e[low] + 4.0; ++j) { if (e[j] > e[peakAt]) peakAt = low = j; else if (e[j] < e[low]) low = j; if (e[low] < e[peakAt] - 28.0 || e[low] < -85.0) break; }
        size_t a = peakAt; while (a < low && e[a] > e[peakAt] - 4.0) ++a;
        if (low >= a + 8 && e[a] - e[low] > 8.0) { double sx = 0, sy = 0, sxx = 0, sxy = 0; const double n = (double) (low - a + 1); for (size_t k = a; k <= low; ++k) { const double x = (double) k * 0.01; sx += x; sy += e[k]; sxx += x * x; sxy += x * e[k]; } const double slope = (n * sxy - sx * sy) / (n * sxx - sx * sx); if (slope < -1.0) t.push_back (-60.0 / slope); }
        i = std::max (j, i + 1); while (i < e.size() && i > 0 && e[i] <= e[i - 1]) ++i;
    }
    return t.size() < 2 ? 0.0 : percentile (t, 0.5);
}

// ------------------------------------------------------------------------------------------------ pitch
/** Strongest steady tone between two frequencies (parabolic peak of a long spectrum); 0 if nothing stands out. */
inline double tone (const Sound& s, double lo, double hi)
{
    const auto sp = spectrum (s, 15); size_t best = 0; for (size_t i = (size_t) (lo / sp.hz); i + 1 < sp.power.size() && (double) i * sp.hz <= hi; ++i) if (i > 0 && (best == 0 || sp.power[i] > sp.power[best])) best = i;
    if (best < 2 || db (sp.power[best]) < -75.0) return 0.0;
    const double a = db (sp.power[best - 1]), b = db (sp.power[best]), c = db (sp.power[best + 1]), d = a - 2 * b + c; return ((double) best + (std::abs (d) > 1.0e-9 ? std::clamp (0.5 * (a - c) / d, -0.5, 0.5) : 0.0)) * sp.hz;
}
inline String note (double hz) { if (hz < 10.0) return "-"; const int m = (int) std::lround (69.0 + 12.0 * std::log2 (hz / 440.0)); const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return String (n[((m % 12) + 12) % 12]) + String (m / 12 - 1); }

// ------------------------------------------------------------------------------------------------ stereo
inline double correlation (const Sound& s) { double lr = 0, ll = 0, rr = 0; for (size_t i = 0; i < s.ch[0].size(); ++i) { const double l = s.ch[0][i], r = s.ch[1][i]; lr += l * r; ll += l * l; rr += r * r; } return ll * rr > 1.0e-12 ? lr / std::sqrt (ll * rr) : (ll + rr > 1.0e-9 ? 0.0 : 1.0); }
/** Side level against mid level, dB (-60 = mono). */
inline double width (const Sound& s) { return std::max (-60.0, rms (s.side()) - rms (s.mid())); }
/** What is lost when the two channels are added to mono, dB (0 = nothing, a fully mono source; 3 = unrelated channels). */
inline double monoLoss (const Sound& s) { return rms (s) - rms (s.mid()); }

// ------------------------------------------------------------------------------------------------ change
/** What the plug-in adds, dB below its output: the part of the output that is not a scaled copy of the input. Up to 15 kHz, so that the roll-off of an oversampling filter does not count. */
inline double added (const Sound& in, const Sound& out)
{
    const auto top = dsp::designBiquad (dsp::FilterType::LowPass, in.rate, 15000.0, 0.7071); double ii = 0, io = 0, oo = 0; const size_t n = std::min (in.ch[0].size(), out.ch[0].size());
    for (size_t c = 0; c < 2; ++c) { dsp::Biquad f[4]; for (auto& b : f) b.setCoeffs (top); for (size_t i = 0; i < n; ++i) { const double a = f[1].process (f[0].process ((double) in.ch[c][i])), b = f[3].process (f[2].process ((double) out.ch[c][i])); ii += a * a; io += a * b; oo += b * b; } }
    return ii < 1.0e-9 || oo < 1.0e-9 ? -100.0 : db (std::max (0.0, oo - io * io / ii) / oo);
}
/** Mean distance (dB) between two tonal balances in third octaves, level ignored. */
inline double toneShift (const Sound& a, const Sound& b)
{
    const auto x = spectrum (a, 12), y = spectrum (b, 12); std::vector<double> d; double m = 0; for (double f = 60.0; f < 14000.0; f *= 1.2599) { d.push_back (y.around (f) - x.around (f)); m += d.back(); } m /= (double) d.size(); double e = 0; for (double v : d) e += std::abs (v - m); return e / (double) d.size();
}
/** How much hits stand out from what surrounds them, dB. */
inline double punch (const Sound& s) { const auto v = sounding (frames (s, 5.0)); return percentile (v, 0.97) - percentile (v, 0.5); }

/** How much the first instant of the hits (given in seconds) stands out from the 60 ms of body behind it, dB. */
inline double snap (const Sound& s, const std::vector<double>& at)
{
    const auto e = frames (s, 3.0); std::vector<double> r;
    for (double t : at) { const int i = (int) (t / 0.003); if (i < 0 || i + 32 >= (int) e.size()) continue; double top = -140.0, body = 0; for (int k = std::max (0, i - 4); k < i + 8; ++k) top = std::max (top, e[(size_t) k]); for (int k = i + 10; k < i + 30; ++k) body += std::pow (10.0, e[(size_t) k] / 10.0); r.push_back (top - db (body / 20.0)); }
    return r.empty() ? 0.0 : percentile (r, 0.5);
}

// ------------------------------------------------------------------------------------------------ what is it?
enum class Kind { Voice, Bass, Drums, Mix };
/** A rough guess from tone, width and attacks; the sentence of the assistant always says what it understood. */
inline Kind kind (const Sound& s)
{
    const auto sp = spectrum (s, 13); const double all = sp.total(), low = sp.level (20.0, 250.0) - all, body = sp.level (180.0, 4500.0) - all, sub = sp.level (20.0, 90.0) - all; const auto h = hits (s, 14.0); const double rate = (double) h.size() / std::max (0.5, s.seconds());
    if (low > -0.8 && punch (s) < 11.0) return Kind::Bass;
    if (rate > 1.4 && punch (s) > 11.0) return Kind::Drums;
    if (width (s) < -16.0 && body > -2.0 && sub < -12.0) return Kind::Voice;
    return Kind::Mix;
}
inline const char* kindName (Kind k) { const char* n[] = { "a voice", "a bass", "drums", "a full mix" }; return n[(size_t) k]; }
/** Moments (30 ms frames) where hiss-like highs rule over the vowels, and where they lie. */
struct Sibilance { std::vector<bool> on; double share = 0, hz = 6500.0; };
inline Sibilance sibilance (const Sound& s)
{
    Sibilance r; const auto hi = frames (band (s, 4500.0, 13000.0), 30.0), lo = frames (band (s, 150.0, 3500.0), 30.0); const double top = percentile (hi, 0.98), voice = percentile (lo, 0.9); int n = 0;
    for (size_t i = 0; i < hi.size(); ++i) { r.on.push_back (hi[i] > lo[i] && hi[i] > top - 14.0 && hi[i] > voice - 24.0); n += r.on.back() ? 1 : 0; }
    r.share = hi.empty() ? 0.0 : (double) n / (double) hi.size(); if (n < 2) return r;
    Sound only = s; const int len = std::max (1, (int) (s.rate * 0.03)); for (auto& c : only.ch) for (size_t i = 0; i < c.size(); ++i) if (const size_t f = i / (size_t) len; f >= r.on.size() || ! r.on[f]) c[i] = 0.0f;
    const auto sp = spectrum (only, 11); double best = -200.0; for (double f = 4000.0; f <= 12000.0; f *= 1.06) if (const double l = sp.around (f, 0.5) - db (f); l > best) { best = l; r.hz = f; }
    return r;
}
/** Mean level (dB) of a zone in the marked frames (or in the others). */
inline double levelWhere (const Sound& s, double f0, double f1, const std::vector<bool>& on, bool wanted = true)
{
    const auto e = frames (band (s, f0, f1), 30.0); double m = 0; int n = 0; for (size_t i = 0; i < std::min (e.size(), on.size()); ++i) if (on[i] == wanted && e[i] > -90.0) { m += e[i]; ++n; } return n > 0 ? m / n : -120.0;
}
/** Marks the 30 ms frames where a sound is clearly present. */
inline std::vector<bool> present (const Sound& s) { const auto e = frames (s, 30.0); const double top = percentile (e, 0.95); std::vector<bool> r; for (double v : e) r.push_back (v > top - 15.0 && v > -70.0); return r; }
/** Excess of a frequency over its surroundings, as in bumps(). */
inline double excessAt (const Spectrum& s, double f) { return s.around (f, 1.0 / 12.0) + db (16.0) - (0.5 * (s.around (f / 1.41, 1.0) + s.around (f * 1.41, 1.0)) + db (4.0 / 3.0)); }
/** Timing of one take against another: lag in ms (positive = "take" comes late) for every second where both sound. */
inline std::vector<double> lags (const Sound& take, const Sound& guide, double mostMs = 500.0)
{
    auto shape = [] (const Sound& s) { auto e = frames (band (s, 150.0, 6000.0), 5.0); const double floor = percentile (e, 0.97) - 35.0; for (auto& v : e) v = std::max (v, floor) - floor; return e; };
    const auto a = shape (take), b = shape (guide); std::vector<double> r; const int w = 240, most = (int) (mostMs / 5.0), n = (int) std::min (a.size(), b.size());
    for (int at = most; at + w + most < n; at += w / 2)
    {
        double mb = 0, best = 0; int lag = 0; for (int i = 0; i < w; ++i) mb += b[(size_t) (at + i)]; mb /= w;
        for (int k = -most; k <= most; ++k) { double ma = 0, ab = 0, aa = 0, bb = 0; for (int i = 0; i < w; ++i) ma += a[(size_t) (at + i + k)]; ma /= w; for (int i = 0; i < w; ++i) { const double x = a[(size_t) (at + i + k)] - ma, y = b[(size_t) (at + i)] - mb; ab += x * y; aa += x * x; bb += y * y; } if (aa * bb > 1.0) { const double c = ab / std::sqrt (aa * bb); if (c > best) { best = c; lag = k; } } }
        if (best > 0.6) r.push_back (lag * 5.0);
    }
    return r;
}

inline String num (double v, int digits = 1) { if (std::abs (v) < 0.5 * std::pow (10.0, -digits)) v = 0.0; return digits > 0 ? String (v, digits) : String (juce::roundToInt (v)); }
inline String dbText (double v, int digits = 1) { return num (v, digits) + " dB"; }
inline String signedText (double v, int digits = 1) { return (v >= 0.0 ? "+" : "") + num (v, digits) + " dB"; }
inline String hzText (double f) { return f >= 995.0 ? num (f / 1000.0, f < 9950.0 ? 1 : 0) + " kHz" : String (juce::roundToInt (f)) + " Hz"; }
inline String msText (double t) { return t >= 1000.0 ? String (t / 1000.0, 2) + " s" : num (t, t < 10.0 ? 1 : 0) + " ms"; }
} // namespace xaza::ear
