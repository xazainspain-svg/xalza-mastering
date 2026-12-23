// XAZA skin kit - live scene of a plug-in. The audio thread copies input and output into a lock-free ring (VisualTap); the editor analyses the
// ring 30 times per second (Frame) and the scene of the plug-in (GUI/Visualizer.h) draws it. Nothing here changes the sound.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#define XAZA_VISUAL_FIRST 1
#include "XazaSkin.h"
#include "XazaVisualTap.h"
#include <array>
#include <complex>
#include <vector>

namespace xazaui
{
using Rect = juce::Rectangle<float>;
using Pt = juce::Point<float>;
using juce::Graphics;
using juce::Path;
inline constexpr float tau = juce::MathConstants<float>::twoPi, halfPi = juce::MathConstants<float>::halfPi;

/** Where the scene stands: it gets its own room next to the original layout, which keeps its size. */
enum class Side { Bottom, Top, Left, Right };
struct Stage
{
    Side side; int size; const char* caption;
    constexpr bool column() const { return side == Side::Left || side == Side::Right; }
    constexpr int addW() const { return column() ? size : 0; }
    constexpr int addH() const { return column() ? 0 : size; }
};

inline float unit (float v) { return juce::jlimit (0.0f, 1.0f, v); }
inline float ramp (float v, float lo, float hi) { return unit ((v - lo) / (hi - lo)); }
inline float dbOf (float power) { return 10.0f * std::log10 (juce::jmax (power, 1.0e-12f)); }

/** What the scenes see: levels, spectra, wave and history of the input (aligned with the output) and of the output. */
struct Frame
{
    static constexpr int bands = 48, waveN = 512, histN = 240, fallN = 40;
    using Bands = std::array<float, bands>;
    double time = 0.0; float dt = 1.0f / 30.0f; bool live = false;
    Bands in {}, out {};                 // 0..1, band level (-72 .. -12 dBFS), 25 Hz .. 20 kHz, with fall-back
    Bands gain {};                       // dB, output against input where there is signal, slow
    Bands add {};                        // 0..1, what is left after subtracting the scaled input: what the plug-in adds
    std::array<float, waveN> inL {}, inR {}, outL {}, outR {};   // about 21 ms, starting at a rising zero crossing
    struct Past { float in = -90.0f, out = -90.0f, gr = 0.0f, hit = 0.0f; };
    std::array<Past, histN> past {};     // newest last, one per frame (8 s): peaks in dBFS, gain change in dB, onset strength
    std::array<Bands, fallN> fall {};    // output spectra, newest first, one every other frame
    float inRms = -90.0f, outRms = -90.0f, inPeak = -90.0f, outPeak = -90.0f, inCrest = 0.0f, outCrest = 0.0f, addDb = -90.0f;
    float corr = 1.0f, mid = 0.0f, side = 0.0f, balance = 0.0f;   // output: correlation, linear RMS of M and S, -1 (L) .. +1 (R)
    float hit = 0.0f; int hits = 0;      // onset envelope 1 -> 0, onsets counted so far
    float orbitX = 0.0f, orbitY = 0.0f, zoom = 1.0f;   // the user turns the scene by dragging, zooms with the wheel, double click = original view

    static float hz (float band) { return 25.0f * std::pow (800.0f, band / (float) (bands - 1)); }
    static float bandAt (float f) { return std::log (juce::jmax (25.0f, f) / 25.0f) / std::log (800.0f) * (float) (bands - 1); }
    static float mean (const Bands& b, float f0, float f1)
    {
        const int a = juce::jlimit (0, bands - 1, juce::roundToInt (bandAt (f0))), z = juce::jlimit (a, bands - 1, juce::roundToInt (bandAt (f1)));
        float s = 0.0f; for (int i = a; i <= z; ++i) s += b[(size_t) i];
        return s / (float) (z - a + 1);
    }
    static float at (const Bands& b, float band)
    {
        const float x = juce::jlimit (0.0f, (float) (bands - 1), band); const int i = juce::jmin ((int) x, bands - 2); const float t = x - (float) i;
        return b[(size_t) i] + t * (b[(size_t) i + 1] - b[(size_t) i]);
    }
    float level() const { return ramp (outRms, -54.0f, -8.0f); }
    float inLevel() const { return ramp (inRms, -54.0f, -8.0f); }
    const Past& ago (float seconds) const { return past[(size_t) juce::jlimit (0, histN - 1, histN - 1 - juce::roundToInt (seconds * 30.0f))]; }
};

/** Fundamental of a wave (normalised autocorrelation, 70 .. 900 Hz), 0 when there is no clear pitch. */
inline float pitchOf (const std::vector<float>& x, double rate)
{
    const int n = (int) x.size(), lo = (int) (rate / 900.0), hi = juce::jmin (n / 2, (int) (rate / 70.0));
    std::vector<float> r ((size_t) hi + 2, 0.0f); float best = 0.0f;
    for (int lag = lo; lag <= hi; ++lag)
    {
        float ab = 0, aa = 1.0e-9f, bb = 1.0e-9f;
        for (int i = 0; i < n - hi; ++i) { const float a = x[(size_t) i], b = x[(size_t) (i + lag)]; ab += a * b; aa += a * a; bb += b * b; }
        best = juce::jmax (best, r[(size_t) lag] = aa < 1.0e-5f ? 0.0f : ab / std::sqrt (aa * bb));
    }
    if (best < 0.75f) return 0.0f;
    for (int lag = lo + 1; lag < hi; ++lag)
        if (r[(size_t) lag] > 0.92f * best && r[(size_t) lag] >= r[(size_t) lag - 1] && r[(size_t) lag] >= r[(size_t) lag + 1])
        {
            const float a = r[(size_t) lag - 1], b = r[(size_t) lag], c = r[(size_t) lag + 1], d = a - 2 * b + c;
            return (float) (rate / ((double) lag + (std::abs (d) > 1.0e-9f ? 0.5 * (a - c) / d : 0.0)));
        }
    return 0.0f;
}

class VisualBase : public juce::Component, private juce::Timer
{
public:
    VisualBase (VisualTap& t, juce::AudioProcessor& p) : tap (t), processor (p)
    {
        setOpaque (false); setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        for (int i = 0; i < fftN; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (tau * (float) i / (float) fftN);
        for (int i = 0; i < fftN / 2; ++i) twiddle[(size_t) i] = std::polar (1.0f, -tau * (float) i / (float) fftN);
        ++tap.viewers; startTimerHz (30);
    }
    ~VisualBase() override { stopTimer(); --tap.viewers; }

    void tick()
    {
        analyse();
        repaint();
    }

    /** Rearranges like xazaui::arrange and then makes room for the scene. "body" is the original area below the header. */
    void place (juce::Component& content, juce::Rectangle<int> body, const std::vector<juce::Rectangle<int>*>& areas, const Stage& s, int margin = 16)
    {
        setBounds ({});
        arrange (content, body, areas);
        const int dx = s.side == Side::Left ? s.size : 0, dy = s.side == Side::Top ? s.size : 0;
        for (auto* c : content.getChildren())
        {
            if (c == this || c->getBounds().isEmpty()) continue;
            if (c->getBounds().getCentreY() < body.getY() - 8) c->setTopLeftPosition (c->getX() + s.addW(), c->getY());   // header controls stay at the right edge
            else c->setTopLeftPosition (c->getX() + dx, c->getY() + dy);
        }
        for (auto* a : areas) *a = a->translated (dx, dy);
        const int gap = 10;
        switch (s.side)
        {
            case Side::Bottom: setBounds (body.getX(), body.getBottom() + gap, body.getWidth(), s.size - gap); break;
            case Side::Top:    setBounds (body.getX(), body.getY(), body.getWidth(), s.size - gap); break;
            case Side::Left:   setBounds (margin, body.getY(), s.size - gap, body.getHeight()); break;
            case Side::Right:  setBounds (body.getRight() + gap, body.getY(), s.size - gap, body.getHeight()); break;
        }
    }

    void mouseDown (const juce::MouseEvent&) override { grabX = frame.orbitX; grabY = frame.orbitY; }
    void mouseDrag (const juce::MouseEvent& e) override { frame.orbitX = grabX + 0.008f * (float) e.getDistanceFromDragStartX(); frame.orbitY = juce::jlimit (-0.6f, 1.3f, grabY + 0.008f * (float) e.getDistanceFromDragStartY()); repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { frame.orbitX = frame.orbitY = grabX = grabY = 0.0f; frame.zoom = 1.0f; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& d) override { frame.zoom = juce::jlimit (0.6f, 2.5f, frame.zoom * std::exp (0.6f * d.deltaY)); repaint(); }

protected:
    Frame frame;
    float cost = 0.0f;                   // milliseconds per picture, smoothed

    /** What the scene shows; in narrow rooms it takes several lines. *Marked* words take the given colours. */
    static void caption (Graphics& g, Rect a, const char* words, const std::vector<Colour>& keys)
    {
        juce::AttributedString t; t.setJustification (juce::Justification::topLeft); const juce::Font font (uiFont (9.5f, juce::Font::bold)); auto next = keys.begin(); bool marked = false;
        for (const auto& part : juce::StringArray::fromTokens (words, "*", "")) { if (part.isNotEmpty()) t.append (part, font, marked && next != keys.end() ? *next++ : scr::dim); marked = ! marked; }
        t.draw (g, a.reduced (9.0f, 6.0f).removeFromTop (40.0f));
    }

private:
    float grabX = 0.0f, grabY = 0.0f;
    static constexpr int fftN = 4096;
    using Cplx = std::complex<float>;

    /** A scene that is costly on this computer is drawn less often, so that several open windows do not hold up the host. */
    void timerCallback() override { if (! isShowing()) return; const int hz = cost > 16.0f ? 12 : cost > 8.0f ? 20 : 30; if (hz != fps) startTimerHz (fps = hz); tick(); }
    int fps = 30;

    void fft (std::vector<Cplx>& data) const
    {
        for (int i = 1, j = 0; i < fftN; ++i) { int bit = fftN >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (data[(size_t) i], data[(size_t) j]); }
        for (int len = 2; len <= fftN; len <<= 1)
            for (int i = 0, step = fftN / len; i < fftN; i += len)
                for (int k = 0; k < len / 2; ++k)
                {
                    auto &p = data[(size_t) (i + k)], &q = data[(size_t) (i + k + len / 2)]; const auto w = twiddle[(size_t) (k * step)];
                    const Cplx v (q.real() * w.real() - q.imag() * w.imag(), q.real() * w.imag() + q.imag() * w.real()); q = p - v; p += v;
                }
    }

    void analyse()
    {
        auto& f = frame;
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        f.dt = lastTime > 0.0 ? juce::jlimit (0.005f, 0.1f, (float) (now - lastTime)) : 1.0f / 30.0f; lastTime = now; f.time += f.dt;
        const double sr = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0;
        const int stride = juce::jmax (1, juce::roundToInt (sr / 48000.0)); const double rate = sr / stride;
        const auto head = tap.written();
        const bool fresh = head != lastHead;     // the host may stop calling the plug-in: then everything falls back to silence
        const auto news = juce::jlimit<juce::int64> (0, fftN * stride, head - lastHead); lastHead = head;

        // newest fftN points at about 48 kHz; the input is read earlier by the latency of the plug-in
        const int late = juce::jlimit (0, VisualTap::size - fftN * stride - 4096, processor.getLatencySamples());
        for (int i = 0; i < fftN; ++i)
        {
            float v[4] {};
            if (fresh)
                for (int k = 0; k < stride; ++k)
                {
                    const auto at = head - (juce::int64) (fftN - i) * stride + k;
                    v[0] += tap.read (0, at - late); v[1] += tap.read (1, at - late); v[2] += tap.read (2, at); v[3] += tap.read (3, at);
                }
            for (int c = 0; c < 4; ++c) x[(size_t) c][(size_t) i] = v[c] / (float) stride;
        }

        // levels over the last 1/30 s or the new block, whichever is longer
        const int span = juce::jlimit (1600, fftN, (int) (news / stride));
        double ii = 0, oo = 0, io = 0, ll = 0, rr = 0, lr = 0, mm = 0, ss = 0; float pi = 0, po = 0;
        for (int i = fftN - span; i < fftN; ++i)
        {
            const float a = x[0][(size_t) i], b = x[1][(size_t) i], l = x[2][(size_t) i], r = x[3][(size_t) i];
            ii += a * a + b * b; oo += l * l + r * r; io += a * l + b * r; ll += l * l; rr += r * r; lr += l * r; mm += 0.25f * (l + r) * (l + r); ss += 0.25f * (l - r) * (l - r);
            pi = juce::jmax (pi, std::abs (a), std::abs (b)); po = juce::jmax (po, std::abs (l), std::abs (r));
        }
        const double k = 1.0 / span;
        const float inR = dbOf ((float) (ii * k * 0.5)), outR = dbOf ((float) (oo * k * 0.5));
        auto follow = [&] (float& v, float to, float up, float down) { v += (to - v) * (1.0f - std::exp (-f.dt / (to > v ? up : down))); };
        follow (f.inRms, juce::jmax (-90.0f, inR), 0.03f, 0.25f); follow (f.outRms, juce::jmax (-90.0f, outR), 0.03f, 0.25f);
        f.inPeak = dbOf (pi * pi); f.outPeak = dbOf (po * po); f.live = f.inRms > -66.0f || f.outRms > -66.0f;
        follow (f.inCrest, f.live ? juce::jlimit (0.0f, 24.0f, f.inPeak - inR) : 0.0f, 0.2f, 0.4f); follow (f.outCrest, f.live ? juce::jlimit (0.0f, 24.0f, f.outPeak - outR) : 0.0f, 0.2f, 0.4f);
        const double e = ll + rr; const bool loud = e * k > 1.0e-7;
        follow (f.corr, loud && ll > 1.0e-9 && rr > 1.0e-9 ? (float) (lr / std::sqrt (ll * rr)) : (loud ? 0.0f : 1.0f), 0.15f, 0.15f);
        follow (f.mid, (float) std::sqrt (mm * k), 0.05f, 0.25f); follow (f.side, (float) std::sqrt (ss * k), 0.05f, 0.25f); follow (f.balance, loud ? (float) ((rr - ll) / e) : 0.0f, 0.2f, 0.2f);

        // onsets: output peak jumps over its recent average
        const float jump = f.outPeak - slowPeak; slowPeak += (juce::jmax (-70.0f, f.outPeak) - slowPeak) * 0.18f;
        f.hit *= std::exp (-f.dt / 0.18f); if (jump > 4.0f && f.outPeak > -48.0f && f.hit < 0.45f) { f.hit = 1.0f; ++f.hits; }
        std::rotate (f.past.begin(), f.past.begin() + 1, f.past.end());
        f.past.back() = { juce::jmax (-90.0f, f.inPeak), juce::jmax (-90.0f, f.outPeak), f.live ? juce::jlimit (-24.0f, 24.0f, outR - inR) : 0.0f, f.hit };

        // spectra: input and output share one complex transform; the residual takes a second one
        const float g = ii > 1.0e-9 ? (float) (io / ii) : 0.0f; double rest = 0;
        for (int i = 0; i < fftN; ++i)
        {
            const float a = 0.5f * (x[0][(size_t) i] + x[1][(size_t) i]), b = 0.5f * (x[2][(size_t) i] + x[3][(size_t) i]), d = b - g * a, w = window[(size_t) i];
            buf[(size_t) i] = { a * w, b * w }; res[(size_t) i] = { d * w, 0.0f }; if (i >= fftN - span) rest += d * d;
        }
        follow (f.addDb, juce::jmax (-90.0f, dbOf ((float) (rest * k))), 0.05f, 0.25f);
        fft (buf); fft (res);
        for (int i = 0; i < fftN / 2; ++i)
        {
            const auto p = buf[(size_t) i], q = std::conj (buf[(size_t) ((fftN - i) % fftN)]);
            power[0][(size_t) i] = 0.25f * std::norm (p + q); power[1][(size_t) i] = 0.25f * std::norm (p - q); power[2][(size_t) i] = std::norm (res[(size_t) i]);
        }
        const float scale = 16.0f / 3.0f / ((float) fftN * (float) fftN);   // sine of amplitude 1 -> about 0 dB summed over the window's main lobe
        const double ratio = std::pow (800.0, 1.0 / (Frame::bands - 1));
        for (int b = 0; b < Frame::bands; ++b)
        {
            const double mid = Frame::hz ((float) b), lo = mid / std::sqrt (ratio) * fftN / rate, hi = mid * std::sqrt (ratio) * fftN / rate;
            float e3[3];
            for (int s = 0; s < 3; ++s)
            {
                double sum = 0; for (int i = (int) lo; i <= (int) hi && i < fftN / 2; ++i) sum += power[(size_t) s][(size_t) i] * (juce::jmin (hi, i + 1.0) - juce::jmax (lo, (double) i));
                e3[s] = dbOf ((float) sum * scale);
            }
            const auto i = (size_t) b;
            auto fall = [&] (float& v, float db) { const float t = ramp (db, -72.0f, -12.0f); v = t > v ? v + 0.65f * (t - v) : juce::jmax (t, v - 1.3f * f.dt); };
            fall (f.in[i], e3[0]); fall (f.out[i], e3[1]); fall (f.add[i], e3[2]);
            if (e3[0] > -74.0f) f.gain[i] += (juce::jlimit (-24.0f, 24.0f, e3[1] - e3[0]) - f.gain[i]) * 0.12f; else f.gain[i] *= 0.97f;
        }
        if ((++count & 1) == 0) { std::rotate (f.fall.begin(), f.fall.end() - 1, f.fall.end()); f.fall.front() = f.out; }

        // wave: 21 ms from a rising zero crossing of the input
        int z = fftN - 2 * Frame::waveN; const int from = z;
        for (int i = 0; i < 700; ++i) if (x[0][(size_t) (from - i)] <= 0.0f && x[0][(size_t) (from - i + 1)] > 0.0f) { z = from - i; break; }
        for (int i = 0; i < Frame::waveN; ++i)
        {
            const auto s = (size_t) (z + 2 * i), d = (size_t) i;
            f.inL[d] = x[0][s]; f.inR[d] = x[1][s]; f.outL[d] = x[2][s]; f.outR[d] = x[3][s];
        }
        mono[0].resize (1024); mono[1].resize (1024); monoRate = rate / 4.0;
        for (int i = 0; i < 1024; ++i)
            for (int s = 0; s < 2; ++s) { float v = 0; for (int q = 0; q < 4; ++q) v += x[(size_t) (2 * s)][(size_t) (4 * i + q)] + x[(size_t) (2 * s + 1)][(size_t) (4 * i + q)]; mono[s][(size_t) i] = v * 0.125f; }
    }

protected:
    std::vector<float> mono[2]; double monoRate = 12000.0;   // input and output at a quarter of the rate, for pitchOf

private:
    VisualTap& tap; juce::AudioProcessor& processor;
    std::array<float, fftN> window {}; std::array<Cplx, fftN / 2> twiddle {};
    std::array<std::vector<float>, 4> x { std::vector<float> (fftN), std::vector<float> (fftN), std::vector<float> (fftN), std::vector<float> (fftN) };
    std::vector<Cplx> buf = std::vector<Cplx> (fftN), res = std::vector<Cplx> (fftN);
    std::array<std::vector<float>, 3> power { std::vector<float> (fftN / 2), std::vector<float> (fftN / 2), std::vector<float> (fftN / 2) };
    juce::int64 lastHead = 0; double lastTime = 0.0; float slowPeak = -70.0f; unsigned count = 0;
};

/** The scene of one plug-in. Scene has: void draw (Graphics&, Rect, const Frame&, Processor&). */
template <class Processor, class Scene>
class Visualizer : public VisualBase
{
public:
    Visualizer (Processor& p, const Stage& s) : VisualBase (p.visualTap, p), proc (p), stage (s) {}
    using VisualBase::place;
    void place (juce::Component& content, juce::Rectangle<int> body, const std::vector<juce::Rectangle<int>*>& areas) { place (content, body, areas, stage); }

    void paint (Graphics& g) override
    {
        const auto a = getLocalBounds().toFloat(); const double began = juce::Time::getMillisecondCounterHiRes();
        {
            const float s = juce::jmax (0.5f, g.getInternalContext().getPhysicalPixelScaleFactor()); const int w = juce::jmax (1, (int) std::ceil (a.getWidth() * s)), h = juce::jmax (1, (int) std::ceil (a.getHeight() * s));
            if (back.getWidth() != w || back.getHeight() != h) { back = juce::Image (juce::Image::ARGB, w, h, true); Graphics b (back); b.addTransform (juce::AffineTransform::scale (s)); screenBox (b, a); }   // the frame never changes: drawn once
            g.setOpacity (1.0f); g.drawImageTransformed (back, juce::AffineTransform::scale (1.0f / s));
        }
        {
            const Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (a.reduced (5.0f).toNearestInt());   // inside the rounded corners; a rectangle, so that pictures are copied and not masked
            if constexpr (requires { scene.listen (mono[0], mono[1], monoRate); }) scene.listen (mono[0], mono[1], monoRate);
            scene.draw (g, a.reduced (6.0f), frame, proc);
        }
        if constexpr (requires { Scene::keys(); }) caption (g, a, stage.caption, Scene::keys()); else caption (g, a, stage.caption, { serB, scr::green });
        cost += 0.1f * ((float) (juce::Time::getMillisecondCounterHiRes() - began) - cost);
    }

private:
    Processor& proc; const Stage stage; Scene scene; juce::Image back;
};

/** Current value of a parameter in its own units (choice: index, switch: 0 / 1). */
template <class Processor> float value (Processor& p, const juce::String& id)
{
    const auto* v = p.state.getRawParameterValue (id); jassert (v != nullptr);
    return v != nullptr ? v->load() : 0.0f;
}

// ------------------------------------------------------------------------------------------------ brushes shared by the scenes
inline void glow (Graphics& g, Pt c, float r, Colour col) { if (r < 0.5f || ! std::isfinite (r)) return; g.setGradientFill (juce::ColourGradient (col, c.x, c.y, col.withAlpha (0.0f), c.x + r, c.y, true)); g.fillEllipse (disc (c, r)); }
inline void dot (Graphics& g, Pt c, float r, Colour col) { g.setColour (col); g.fillEllipse (disc (c, r)); }
inline void ring (Graphics& g, Pt c, float r, float t, Colour col) { g.setColour (col); g.drawEllipse (disc (c, r), t); }
inline void line (Graphics& g, Pt a, Pt b, float t, Colour col) { g.setColour (col); g.drawLine ({ a, b }, t); }
inline void ink (Graphics& g, const Path& p, float t, Colour col) { g.setColour (col); g.strokePath (p, juce::PathStrokeType (t, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
inline void fill (Graphics& g, const Path& p, Colour col) { g.setColour (col); g.fillPath (p); }
inline void words (Graphics& g, const juce::String& s, Rect r, float h, Colour col, juce::Justification j = juce::Justification::centred)
{ g.setColour (col); g.setFont (uiFont (h, juce::Font::bold)); g.drawText (s, r, j, false); }
inline Pt polar (Pt c, float r, float a) { return { c.x + r * std::sin (a), c.y - r * std::cos (a) }; }   // 0 = up, clockwise
inline Colour hue (int i) { const Colour c[] = { scr::green, serA, serB, serC, serD, serE, serF, serG }; return c[(size_t) (i & 7)]; }
inline float ease (float now, float to, float dt, float seconds) { return now + (to - now) * (1.0f - std::exp (-dt / seconds)); }
template <class F> Path trace (int n, F&& f) { Path p; for (int i = 0; i < n; ++i) { const Pt q = f (i); if (i == 0) p.startNewSubPath (q); else p.lineTo (q); } return p; }
inline juce::String signedDb (float v, int digits = 1) { return (v > 0.0f ? "+" : "") + juce::String (v, digits) + " dB"; }
} // namespace xazaui

#include "Xaza3D.h"
