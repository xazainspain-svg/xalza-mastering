// Runs the assistant of one plug-in on synthetic music with known answers, through the same path as the button: listen, rehearse, apply, compare.
//   assist_NNN                 the case of this plug-in, with its check
//   assist_NNN all             every material: nothing may crash or leave the numbers
//   assist_NNN press           presses the real button in the real editor while another thread plays, as in a host
//   assist_NNN file.wav [.. ]  real audio (second file = sidechain)
//   SHOT=out.png               also draws the editor with the result
#include "PluginEditor.h"
#include <iostream>
#include <thread>

using namespace xaza::ear;
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
static const int number = juce::String (LAB_NUMBER).getIntValue();
constexpr double sr = 48000.0;
using Session = xazaui::AssistSession<LAB_PROCESSOR, xazaui::Assistant>;

// ------------------------------------------------------------------------------------------------ material
struct Rng { unsigned s = 12345; float operator()() { s = s * 1664525u + 1013904223u; return (float) (int) s / 2147483648.0f; } };
static Sound blank (double seconds) { Sound s; s.rate = sr; for (auto& c : s.ch) c.assign ((size_t) (seconds * sr), 0.0f); return s; }
static void add (Sound& a, const Sound& b, double gain, double lateMs = 0.0) { const float g = (float) std::pow (10.0, gain / 20.0); const size_t d = (size_t) (lateMs * 0.001 * sr); for (size_t c = 0; c < 2; ++c) for (size_t i = 0; i + d < a.ch[c].size() && i < b.ch[c].size(); ++i) a.ch[c][i + d] += g * b.ch[c][i]; }
static Sound level (Sound s, double peakDb) { return s.gained (peakDb - peak (s)); }

/** 100 BPM: kick 1 and 3, snare 2 and 4, hats on eighths. */
static Sound drums (double seconds, double bpm = 100.0)
{
    auto s = blank (seconds); Rng r; const double beat = 60.0 / bpm; const int n = s.size();
    auto hit = [&] (double at, double len, auto&& f) { for (int i = (int) (at * sr), k = 0; i < n && k < (int) (len * sr); ++i, ++k) { const auto v = f (k / sr); s.ch[0][(size_t) i] += v; s.ch[1][(size_t) i] += v; } };
    for (int b = 0; b * beat < seconds; ++b)
    {
        double ph = 0; if (b % 2 == 0) hit (b * beat, 0.4, [&] (double t) { ph += 2 * xaza::dsp::pi * (52.0 + 130.0 * std::exp (-t * 45.0)) / sr; return (float) (0.9 * std::sin (ph) * std::exp (-t * 9.0) + 0.25 * r() * std::exp (-t * 400.0)); });
        else hit (b * beat, 0.35, [&] (double t) { return (float) (0.45 * std::sin (2 * xaza::dsp::pi * 190.0 * t) * std::exp (-t * 22.0) + 0.5 * r() * std::exp (-t * 16.0)); });
        for (int h = 0; h < 2; ++h) { float z = 0; hit ((b + 0.5 * h) * beat, 0.08, [&] (double t) { const float w = r(); const float v = w - z; z = w; return (float) (0.16 * v * std::exp (-t * 60.0)); }); }
    }
    return level (s, -3.0);
}
static Sound bass (double seconds, bool wide = false)
{
    auto s = blank (seconds); const double f[] = { 55.0, 55.0, 65.4, 49.0 }, g[] = { 1.0, 0.45, 0.8, 0.35 }; double ph = 0;
    for (int i = 0; i < s.size(); ++i) { const double t = i / sr, u = std::fmod (t, 0.6); const int k = (int) (t / 0.6) % 4; ph += 2 * xaza::dsp::pi * f[k] / sr; const double e = g[k] * (1 - std::exp (-u * 300)) * std::exp (-u * 1.8) * std::min (1.0, (0.6 - u) * 60.0); const double v = e * (std::sin (ph) + 0.18 * std::sin (2 * ph) + 0.07 * std::sin (3 * ph)); s.ch[0][(size_t) i] = (float) v; s.ch[1][(size_t) i] = (float) (wide ? e * (std::sin (ph + 1.3) + 0.18 * std::sin (2 * ph + 2.0)) : v); }
    return level (s, -3.0);
}
/** Glottal pulses through three formants, words of different loudness, S sounds at 7.2 kHz and a pause after every fourth word. */
static Sound voice (double seconds, double detune = 0.0, bool ess = true)
{
    auto s = blank (seconds); Rng r; double ph = 0; double z[4][2] {}; const double g[] = { 1.0, 0.4, 0.7, 0.28, 0.9, 0.5 }; const double vowel[3][3] = { { 700, 1200, 2600 }, { 400, 2000, 2700 }, { 500, 900, 2500 } };
    auto reson = [&] (int k, double x, double f, double q) { const double w = 2 * xaza::dsp::pi * f / sr, a = std::sin (w) / (2 * q), a0 = 1 + a, y = (a * x + z[k][0]) / a0; z[k][0] = z[k][1] + 2 * std::cos (w) * y; z[k][1] = -a * x - (1 - a) * y; return y; };
    for (int i = 0; i < s.size(); ++i)
    {
        const double t = i / sr, word = 0.42; const int k = (int) (t / word); const double u = std::fmod (t, word) / word; const bool rest = k % 5 == 4; const double f0 = 196.0 * std::pow (2.0, (std::sin (k * 1.7) * 3.0 + 0.3 * std::sin (2 * xaza::dsp::pi * 5.3 * t) + detune / 100.0) / 12.0);
        ph += f0 / sr; ph -= std::floor (ph); const double e = rest ? 0.0 : g[k % 6] * std::clamp (std::min (u * 14.0, (0.78 - u) * 9.0), 0.0, 1.0); const double p = (1.0 - 2.0 * ph) + (ph < 0.1 ? 2.0 : 0.0); double v = 0; for (int j = 0; j < 3; ++j) v += reson (j, p * e, vowel[k % 3][j], 7.0) * (j == 0 ? 1.0 : 0.5);
        const double sss = ess && ! rest && k % 2 == 0 ? std::clamp (std::min ((u - 0.8) * 30.0, (0.99 - u) * 30.0), 0.0, 1.0) : 0.0; v += 1.1 * sss * reson (3, (double) r(), 7200.0, 2.5); s.ch[0][(size_t) i] = s.ch[1][(size_t) i] = (float) v;
    }
    return level (s, -6.0);
}
static Sound chords (double seconds)
{
    auto s = blank (seconds); const double f[] = { 220.0, 261.6, 329.6, 440.0 }; Rng r; float l = 0, q = 0;
    for (int i = 0; i < s.size(); ++i) { const double t = i / sr; double a = 0, b = 0; for (int k = 0; k < 4; ++k) for (int h = 1; h < 12; ++h) { a += std::sin (2 * xaza::dsp::pi * f[k] * h * 1.002 * t + k * h) / (h * 1.3); b += std::sin (2 * xaza::dsp::pi * f[k] * h * 0.998 * t + 2.0 * k + h) / (h * 1.3); } l += 0.5f * (r() - l); q += 0.5f * (r() - q); s.ch[0][(size_t) i] = (float) (a + 0.2 * l); s.ch[1][(size_t) i] = (float) (b + 0.2 * q); }
    return level (s, -12.0);
}
static Sound mix (double seconds, bool wideBass = false) { auto s = drums (seconds); add (s, bass (seconds, wideBass), -4.0); add (s, voice (seconds), -1.0); add (s, chords (seconds), -2.0); return level (s, -3.0); }
static Sound peaking (const Sound& s, double f, double g, double q) { Sound o = s; xaza::dsp::BiquadCoeffs k = xaza::dsp::designBiquad (xaza::dsp::FilterType::Bell, sr, f, q, g); for (auto& c : o.ch) { xaza::dsp::Biquad b; b.setCoeffs (k); b.process (c.data(), (int) c.size()); } return o; }

struct Case { Sound in, side; };
static Case material()
{
    const double t = xazaui::Assistant::job.seconds + 1.0; Case c; c.side = blank (t);
    switch (number)
    {
        case 1: case 21: c.in = peaking (peaking (mix (t), 3150.0, 11.0, 6.0), number == 1 ? 420.0 : 5200.0, 10.0, 5.0); break;
        case 2: { c.in = mix (t); Rng r; float y = 0, x = 0; for (auto& ch : c.in.ch) for (auto& v : ch) { y += 0.0012f * (r() - y); x += 0.0012f * (y - x); v += 4.0f * x; } break; }
        case 3: { const auto m = mix (t); auto bright = peaking (m, 4000.0, 5.0, 0.5); c.in = m; c.in.ch[1] = bright.ch[1]; break; }
        case 9: c.in = peaking (mix (t), 15000.0, -14.0, 0.35); break;
        case 5: case 26: case 32: case 35: case 44: case 54: case 67: case 69: case 72: case 73: case 75: case 15: case 17: case 30: c.in = voice (t); break;
        case 8: case 14: case 29: case 34: c.in = bass (t); break;
        case 16: case 18: case 20: case 23: case 40: case 70: case 68: case 66: c.in = drums (t, number == 68 ? 93.0 : 100.0); break;
        case 10: { c.in = chords (t); add (c.in, drums (t), -6.0); c.side = voice (t); break; }
        case 27: c.in = bass (t); c.side = drums (t); break;
        case 57: c.in = peaking (mix (t), 100.0, 5.0, 0.7).gained (-6.0); c.side = mix (t); break;
        case 63: case 64: { c.side = voice (t); c.in = blank (t); add (c.in, voice (t, number == 64 ? 40.0 : 0.0), -3.0, 80.0); break; }
        case 53: case 76: c.in = mix (t, true); break;
        case 55: { c.in = mix (t); for (auto& v : c.in.ch[1]) v *= -0.7f; break; }
        case 65: { c.in = voice (t).gained (9.0); Rng r; for (size_t k = 0; k < 2; ++k) for (size_t i = 0; i < c.in.ch[k].size(); ++i) { auto& v = c.in.ch[k][i]; v += 0.01f * (float) (std::sin (2 * xaza::dsp::pi * 50.0 * (double) i / sr) + 0.6 * std::sin (2 * xaza::dsp::pi * 150.0 * (double) i / sr)) + 0.004f * r(); v = std::clamp (v, -0.8f, 0.8f); if (i % 70001 == 70000) v += 0.5f; } break; }
        case 74: { c.in = blank (t); Rng r; float lo = 0, l2 = 0, l3 = 0; for (size_t k = 0; k < 2; ++k) for (size_t i = 0; i < c.in.ch[k].size(); ++i) { const double u = std::fmod ((double) i / sr, 1.5); const float w = r(); lo += 0.03f * (w - lo); l2 += 0.03f * (lo - l2); l3 += 0.03f * (l2 - l3); c.in.ch[k][i] = (float) (0.4 * (w - lo) * std::exp (-6.9078 * u / 0.8) + 2.0 * l3 * std::exp (-6.9078 * u / 1.2)); } break; }
        case 60: { c.in = blank (t); break; }
        case 24: { c.in = mix (t); const size_t h = c.in.ch[0].size() / 2; for (auto& ch : c.in.ch) for (size_t i = 0; i < h; ++i) ch[i] *= 0.1f; break; }
        default: c.in = mix (t);
    }
    return c;
}

/** Plays through the real processor in blocks, as a host does. */
static Sound host (LAB_PROCESSOR& p, const Case& c, int samples, bool room = false)
{
    juce::AudioBuffer<float> b (std::max (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), 512); juce::MidiBuffer m; Sound out = blank (samples / sr); std::vector<float> echo (512, 0.0f); static xaza::dsp::Biquad mode; if (room) mode.setCoeffs (xaza::dsp::designBiquad (xaza::dsp::FilterType::Bell, sr, 63.0, 3.0, 9.0));
    for (int at = 0; at + 512 <= samples; at += 512)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch) for (int i = 0; i < 512; ++i) { const auto& s = ch < 2 ? c.in : c.side; b.setSample (ch, i, room ? echo[(size_t) i] : (at + i < s.size() ? s.ch[(size_t) (ch % 2)][(size_t) (at + i)] : 0.0f)); }
        p.processBlock (b, m); for (int i = 0; i < 512; ++i) { for (int ch = 0; ch < 2; ++ch) out.ch[(size_t) ch][(size_t) (at + i)] = b.getSample (ch, i); if (room) echo[(size_t) i] = (float) mode.process (0.3 * b.getSample (0, i)); }
    }
    return out;
}

static int failures = 0;
static void expect (bool ok, const juce::String& what) { if (! ok) { ++failures; std::cout << "   FAILED: " << what << "\n"; } }
static void near (double v, double want, double tol, const juce::String& what) { expect (std::abs (v - want) <= tol, what + " = " + juce::String (v, 3) + ", expected " + juce::String (want, 3)); }

static juce::String runOnce (LAB_PROCESSOR& p, const Case& c, bool print = true)
{
    std::map<juce::String, float> was; for (auto* q : p.getParameters()) if (auto* a = dynamic_cast<juce::RangedAudioParameter*> (q)) was[a->getParameterID()] = a->getValue();
    Session s (p); s.listen(); const int need = (int) (xazaui::Assistant::job.seconds * sr) + 1024; host (p, c, need + 24000, number == 60); 
    if (! s.ready()) { expect (peak (c.in) < -55.0, "the take never filled"); return {}; }
    const double t0 = juce::Time::getMillisecondCounterHiRes(); s.work(); const double ms = juce::Time::getMillisecondCounterHiRes() - t0; s.finish();
    if (print) std::cout << LAB_NUMBER << " " << xazaui::Assistant::job.name << " [" << (int) ms << " ms] " << s.said << "\n";
    expect (s.said.isNotEmpty() && ! s.said.containsIgnoreCase ("nan") && ! s.said.contains ("inf "), "sentence: " + s.said); expect (s.said.length() < 330, "sentence too long: " + juce::String (s.said.length()));
    if (print) { std::cout << "      "; for (const auto& x : s.changes) { auto* q = p.state.getParameter (x.id); std::cout << x.id << "=" << q->getText (q->getValue(), 20) << " "; } std::cout << "\n"; }
    const auto out = host (p, c, 48000); for (const auto& ch : out.ch) for (float v : ch) if (! std::isfinite (v) || std::abs (v) > 30.0f) { expect (false, "output out of range"); break; }
    std::map<juce::String, float> found; for (const auto& x : s.changes) found[x.id] = p.state.getParameter (x.id)->getValue();
    s.apply (false); for (const auto& [id, v] : was) expect (std::abs (p.state.getParameter (id)->getValue() - v) < 1.0e-5f, "BEFORE does not restore " + id);
    s.apply (true); for (const auto& [id, v] : found) expect (std::abs (p.state.getParameter (id)->getValue() - v) < 1.0e-5f, "AFTER does not restore " + id);
    return s.said;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; std::unique_ptr<juce::AudioProcessor> made (createPluginFilter()); auto& p = dynamic_cast<LAB_PROCESSOR&> (*made); p.setRateAndBufferSizeDetails (sr, 512); p.prepareToPlay (sr, 512); juce::String said;
    if (argc > 1 && juce::String (argv[1]) == "all")
    {
        const double t = xazaui::Assistant::job.seconds + 0.5; Rng r; auto noise = blank (t); for (auto& ch : noise.ch) for (auto& v : ch) v = 0.9f * r(); auto faint = voice (t).gained (-40.0); auto click = blank (t); for (auto& ch : click.ch) ch[100] = 0.9f; auto dc = blank (t); for (auto& ch : dc.ch) for (auto& v : ch) v = 0.5f;
        for (const auto& s : { mix (t), voice (t), drums (t), bass (t), noise, faint, click, dc, drums (t).gained (12.0) }) runOnce (p, { s, voice (t) });
        std::cout << LAB_NUMBER << (failures ? " FAILED\n" : " ok\n"); return failures;
    }
    if (argc > 1 && juce::String (argv[1]) == "press")
    {
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); juce::TextButton* go = nullptr; juce::TextButton* compare = nullptr;
        std::function<void (juce::Component&)> look = [&] (juce::Component& x) { if (dynamic_cast<xazaui::AssistBar<LAB_PROCESSOR, xazaui::Assistant>*> (&x)) { go = dynamic_cast<juce::TextButton*> (x.getChildComponent (0)); compare = dynamic_cast<juce::TextButton*> (x.getChildComponent (1)); } for (auto* k : x.getChildren()) look (*k); }; look (*e);
        if (go == nullptr || compare == nullptr) { std::cout << LAB_NUMBER << " FAILED: no assistant in the editor\n"; return 1; }
        std::atomic<bool> playing { true }; const auto c = material(); std::thread audio ([&] { while (playing) host (p, c, 24000, number == 60); });
        struct Watch : juce::Timer { std::function<void()> f; void timerCallback() override { f(); } } watch; int ticks = 0; bool heard = false; watch.f = [&]
        {
            heard = heard || go->getButtonText() == "STOP"; const bool end = heard && go->isEnabled() && go->getButtonText() != "STOP";
            if (end && compare->isVisible()) { expect (compare->getButtonText() == "BEFORE", "the button offers BEFORE"); compare->onClick(); expect (compare->getButtonText() == "AFTER", "then AFTER"); }
            if (end || ++ticks > 900) { expect (end, "it never finished"); watch.stopTimer(); juce::MessageManager::getInstance()->stopDispatchLoop(); }
        };
        go->onClick(); watch.startTimer (100); juce::MessageManager::getInstance()->runDispatchLoop();
        go->onClick(); e.reset();   // closing the window in the middle of a take must be safe
        playing = false; audio.join(); std::cout << LAB_NUMBER << (failures ? " FAILED\n" : " ok\n"); return failures;
    }
    if (argc > 1)
    {
        auto load = [] (const char* f) { juce::AudioFormatManager m; m.registerBasicFormats(); std::unique_ptr<juce::AudioFormatReader> rd (m.createReaderFor (juce::File::getCurrentWorkingDirectory().getChildFile (f))); juce::AudioBuffer<float> b (2, (int) rd->lengthInSamples); rd->read (&b, 0, b.getNumSamples(), 0, true, true); Sound s; s.rate = sr; for (int c = 0; c < 2; ++c) s.ch[(size_t) c].assign (b.getReadPointer (c), b.getReadPointer (c) + b.getNumSamples()); return s; };
        const auto a = load (argv[1]); said = runOnce (p, { a, argc > 2 ? load (argv[2]) : a });
    }
    else
    {
        const auto c = material(); said = runOnce (p, c); [[maybe_unused]] auto v = [&] (const char* id) { return (double) p.state.getRawParameterValue (id)->load(); }; auto has = [&] (const char* t) { expect (said.contains (t), "should say '" + juce::String (t) + "'"); };
#include "checks.h"
    }
    if (const auto shot = juce::SystemStats::getEnvironmentVariable ("SHOT", {}); shot.isNotEmpty())
    {
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); std::function<bool (juce::Component&)> tell = [&] (juce::Component& c) { if (auto* bar = dynamic_cast<xazaui::AssistBar<LAB_PROCESSOR, xazaui::Assistant>*> (&c)) { if (said.isNotEmpty() && ! juce::SystemStats::getEnvironmentVariable ("REST", {}).isNotEmpty()) bar->show (said); return true; } for (auto* k : c.getChildren()) if (tell (*k)) return true; return false; }; tell (*e);
        juce::File f (shot); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds(), true, 1.0f), o);
    }
    std::cout << LAB_NUMBER << (failures ? " FAILED\n" : " ok\n"); return failures;
}
