// XAZA assistant kit - one useful job per plug-in. The plug-in listens to a few seconds of the user's audio, rehearses on it with a second,
// silent instance of itself, sets its own controls and says in one sentence what it did. BEFORE / AFTER goes back and forth.
// The job of each plug-in is in its GUI/Assistant.h; the measurements are in XazaEar.h. The sound path is not touched.
//
//   struct Assistant
//   {
//       static constexpr xazaui::Job job { "NAME ON THE BUTTON", "WHAT IT IS FOR", "WHAT TO PLAY", seconds };
//       template <class Rehearsal> static juce::String solve (Rehearsal& r);     // worker thread: measure, r.set (...), return the sentence
//   };
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "XazaEar.h"
#include "XazaSkin.h"
#include "XazaVisualTap.h"
#include <map>

namespace xazaui
{
namespace ear = xaza::ear;
struct Job { const char* name; const char* use; const char* play; double seconds; bool sidechain = false; float noise = 0.0f; };
struct Stopped {};   // thrown inside the worker when the editor closes

template <class Processor>
class Rehearsal
{
public:
    ear::Sound in, side;    // the whole take; side = sidechain input
    double bestFrom = 0.0;  // start of the loudest passage, seconds
    juce::String memo;      // anything the job wants to hand to its finish()

    /** Message thread. Copies the present settings of the real plug-in. */
    Rehearsal (Processor& real, const std::vector<std::vector<float>>& take, int length, double sampleRate) : probe (std::make_unique<Processor>())
    {
        const auto n = (size_t) length; in.rate = side.rate = rate = sampleRate;
        auto channel = [&] (size_t c) { return c < take.size() ? std::vector<float> (take[c].begin(), take[c].begin() + (std::ptrdiff_t) n) : std::vector<float> (n, 0.0f); };
        const bool mono = real.getMainBusNumInputChannels() < 2; const size_t s = mono ? 1 : 2;
        in.ch = { channel (0), channel (mono ? 0 : 1) }; side.ch = { channel (s), take.size() > s + 1 ? channel (s + 1) : channel (s) };
        for (auto* p : real.getParameters())
            if (auto* q = dynamic_cast<juce::RangedAudioParameter*> (p)) { start[q->getParameterID()] = q->getValue(); if (auto* mine = probe->state.getParameter (q->getParameterID())) mine->setValueNotifyingHost (q->getValue()); }
        for (const char* off : { "bypass", "delta", "listen", "solo" }) if (auto* p = probe->state.getParameter (off)) p->setValueNotifyingHost (0.0f);
        block.setSize (juce::jmax (probe->getTotalNumInputChannels(), probe->getTotalNumOutputChannels()), blockSize);
        const int want = juce::jmin (in.size(), (int) (excerptSeconds * rate)), step = juce::jmax (1, (int) (0.25 * rate)); double best = -1.0;
        std::vector<double> sum { 0.0 }; for (int at = 0; at + step <= in.size(); at += step) { double e = 0; for (const auto& c : in.ch) for (int i = 0; i < step; ++i) e += (double) c[(size_t) (at + i)] * c[(size_t) (at + i)]; sum.push_back (sum.back() + e); }
        const int width = want / step; for (int i = 0; i + width < (int) sum.size(); ++i) if (const double e = sum[(size_t) (i + width)] - sum[(size_t) i]; e > best * 1.0001) { best = e; from = i * step; }
        count = want; bestFrom = from / rate;
    }

    bool hasSide() const { return ear::peak (side) > -70.0; }

    // ---- controls (in their own units; choice: index, switch: 0 / 1)
    void set (const juce::String& id, double v)
    {
        auto* p = probe->state.getParameter (id); jassert (p != nullptr); if (p == nullptr) return;
        p->setValueNotifyingHost (p->convertTo0to1 ((float) juce::jlimit ((double) p->getNormalisableRange().start, (double) p->getNormalisableRange().end, v))); touched.addIfNotAlreadyThere (id);
    }
    double get (const juce::String& id) const { const auto* v = probe->state.getRawParameterValue (id); jassert (v != nullptr); return v != nullptr ? v->load() : 0.0; }
    juce::String text (const juce::String& id) const { auto* p = probe->state.getParameter (id); return p != nullptr ? tidy (p->getCurrentValueAsText()) : juce::String(); }
    /** "2018.15 Hz" -> "2018 Hz", "70.31 %" -> "70 %", "-13.98 dB" -> "-14.0 dB": no more digits than an ear can use. */
    static juce::String tidy (const juce::String& s)
    {
        const auto number = s.initialSectionContainingOnly ("+-0123456789."); const int point = number.indexOfChar ('.'); if (point < 0) return s;
        const double v = number.getDoubleValue(); const auto unit = s.substring (number.length()); const int had = number.length() - point - 1;
        const int digits = unit.contains ("%") || std::abs (v) >= 100.0 ? 0 : juce::jmin (had, unit.contains ("dB") || unit.contains ("ms") || std::abs (v) >= 10.0 ? 1 : 2);
        return (number.startsWithChar ('+') ? "+" : "") + ear::num (v, digits) + unit;
    }
    /** Index of the choice whose number (its text) is nearest, on a logarithmic scale: "2.50 kHz", "30 ms", "0.6 s" ... */
    int nearest (const juce::String& id, double wanted) const
    {
        int best = 0; double off = 1.0e9;
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (probe->state.getParameter (id)))
            for (int i = 0; i < p->choices.size(); ++i) { const auto t = p->choices[i]; const double v = t.retainCharacters ("0123456789.").getDoubleValue() * (t.containsIgnoreCase ("k") ? 1000.0 : 1.0); if (v > 0.0 && std::abs (std::log (v / wanted)) < off) { off = std::abs (std::log (v / wanted)); best = i; } }
        return best;
    }

    // ---- sound
    /** From here on excerpt() and render() cover the whole take: for jobs about loud against soft. */
    void useWholeTake() { from = 0; count = in.size(); bestFrom = 0.0; }
    /** A shorter passage, for engines that take long to run and do not need to see more than a bar. */
    void useShortPassage (double seconds) { const int n = juce::jmin (count, (int) (seconds * rate)); from += (count - n) / 2; count = n; bestFrom = from / rate; }
    /** The loudest passage of the input, the one every rehearsal plays. */
    ear::Sound excerpt() const { return in.cut (from, count); }
    ear::Sound sideExcerpt() const { return side.cut (from, count); }
    /** Plays the passage through the plug-in with the present settings: same length, latency removed, half a second of run-up. */
    ear::Sound render() { return play (from, count); }
    /** Plays the whole take and "tail" seconds of silence after it. */
    ear::Sound renderAll (double tail = 0.0) { return play (0, in.size() + (int) (tail * rate)); }

    /** Looks for the value of a control where "metric (output)" reaches the goal; the metric must rise or fall steadily. Returns the metric reached. */
    template <class F> double search (const juce::String& id, double lo, double hi, double goal, F&& metric, int steps = 6)
    {
        auto at = [&] (double v) { set (id, v); return (double) metric (render()); };
        const double a = at (lo), b = at (hi); const bool rises = b >= a;
        if (rises ? goal <= a : goal >= a) return at (lo);
        if (rises ? goal >= b : goal <= b) return b;
        double m = b; for (int i = 0; i < steps; ++i) { const double mid = 0.5 * (lo + hi); m = at (mid); if ((m < goal) == rises) lo = mid; else hi = mid; }
        return m;
    }
    /** Tries every index of a choice and keeps the one with the smallest cost. */
    template <class F> int choose (const juce::String& id, int options, F&& cost)
    {
        int best = 0; double least = 1.0e30; for (int i = 0; i < options; ++i) { set (id, i); const double c = cost (i); if (c < least) { least = c; best = i; } }
        set (id, best); return best;
    }
    /** Sets the output control so that input and output are equally loud: what is heard afterwards is the work, not the volume. */
    double match (const juce::String& id = "output") { for (int i = 0; i < 2; ++i) set (id, get (id) + ear::loudness (excerpt()) - ear::loudness (render())); return get (id); }

    /** What changed: control, value before, value after (normalised). */
    struct Change { juce::String id; float before, after; };
    std::vector<Change> changes() const
    {
        std::vector<Change> r; for (const auto& id : touched) { const float now = probe->state.getParameter (id)->getValue(), was = start.at (id); if (std::abs (now - was) > 1.0e-6f) r.push_back ({ id, was, now }); }
        return r;
    }
    std::atomic<bool> stop { false };
    Processor& plugin() { return *probe; }

private:
    ear::Sound play (int first, int length)
    {
        probe->setRateAndBufferSizeDetails (rate, blockSize); probe->prepareToPlay (rate, blockSize); probe->reset();
        const int runUp = juce::jmin (first, (int) (0.5 * rate)); ear::Sound out; out.rate = rate; for (auto& c : out.ch) c.assign ((size_t) length, 0.0f);
        juce::MidiBuffer midi; int skip = runUp + probe->getLatencySamples(); const int mains = probe->getMainBusNumInputChannels();
        for (int at = 0; at < length + skip; at += blockSize)
        {
            if (stop) throw Stopped();
            block.clear();
            for (int c = 0; c < block.getNumChannels(); ++c)
            {
                const auto& s = c < mains ? in.ch[(size_t) juce::jmin (c, 1)] : side.ch[(size_t) juce::jmin (c - mains, 1)]; auto* d = block.getWritePointer (c);
                for (int i = 0; i < blockSize; ++i) if (const int k = first - runUp + at + i; k >= 0 && k < (int) s.size()) d[i] = s[(size_t) k];
            }
            probe->processBlock (block, midi);
            skip = runUp + probe->getLatencySamples();
            for (int i = 0; i < blockSize; ++i) if (const int k = at + i - skip; k >= 0 && k < length) for (size_t c = 0; c < 2; ++c) out.ch[c][(size_t) k] = block.getSample (juce::jmin ((int) c, probe->getMainBusNumOutputChannels() - 1), i);
        }
        return out;
    }
    static constexpr int blockSize = 512; static constexpr double excerptSeconds = 4.0;
    std::unique_ptr<Processor> probe; juce::AudioBuffer<float> block; double rate = 48000.0; int from = 0, count = 0;
    std::map<juce::String, float> start; juce::StringArray touched;
};

/** Listening, work and result, without any drawing. Message thread, except work(). */
template <class Processor, class Assistant>
class AssistSession
{
public:
    using Play = Rehearsal<Processor>;
    explicit AssistSession (Processor& p) : proc (p) {}
    double rate() const { return proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0; }
    void listen() { proc.visualTap.take.arm ((int) (Assistant::job.seconds * rate()), Assistant::job.sidechain ? 4 : 2, Assistant::job.noise); }
    bool ready() { auto& t = proc.visualTap.take; if (t.state != Take::Full) return false; play = std::make_unique<Play> (proc, t.samples(), t.got, rate()); t.cancel(); return true; }
    /** Any thread. */
    void work()
    {
        try
        {
            if (ear::peak (play->in) < -60.0 || ear::loudness (play->in) < -60.0) said = "I heard almost nothing. Press play and try again.";
            else if (Assistant::job.sidechain && ! play->hasSide()) said = "Nothing arrived at the sidechain input. Send the other track there and try again.";
            else said = Assistant::solve (*play);
        }
        catch (const Stopped&) {}
    }
    void finish()
    {
        if constexpr (requires { Assistant::finish (proc, *play); }) Assistant::finish (proc, *play);
        changes = play->changes(); play.reset(); apply (true);
    }
    void apply (bool after)
    {
        for (const auto& c : changes) if (auto* p = proc.state.getParameter (c.id)) { p->beginChangeGesture(); p->setValueNotifyingHost (after ? c.after : c.before); p->endChangeGesture(); }
        isAfter = after;
    }
    std::unique_ptr<Play> play; std::vector<typename Play::Change> changes; juce::String said; bool isAfter = false;

private:
    Processor& proc;
};

template <class Processor, class Assistant>
class AssistBar : public juce::Component, private juce::Timer, private juce::Thread
{
public:
    static constexpr int height = 50;
    explicit AssistBar (Processor& p) : juce::Thread ("XAZA assistant"), proc (p), session (p)
    {
        go.setButtonText (Assistant::job.name); compare.setButtonText ("BEFORE");
        go.setTooltip (juce::String (Assistant::job.play) + " The controls move by themselves; nothing else in your project changes.");
        compare.setTooltip ("Switches between your settings and the ones it found, to compare.");
        go.onClick = [this] { press(); }; compare.onClick = [this] { session.apply (! session.isAfter); refresh(); };
        addAndMakeVisible (go); addChildComponent (compare);
    }
    ~AssistBar() override { stopTimer(); proc.visualTap.take.cancel(); if (session.play != nullptr) session.play->stop = true; stopThread (20000); }

    void place (int x, int y, int w) { setBounds (x, y, w, height - 10); }
    void resized() override { auto r = getLocalBounds().reduced (4); go.setBounds (r.removeFromLeft (juce::jmin (210, r.getWidth() * 2 / 5))); compare.setBounds (r.removeFromRight (74)); }

    void paint (juce::Graphics& g) override
    {
        panelBox (g, getLocalBounds().toFloat());
        auto r = getLocalBounds().reduced (4).withTrimmedLeft (go.getWidth() + 10).withTrimmedRight (compare.isVisible() ? compare.getWidth() + 8 : 4);
        const auto& take = proc.visualTap.take; juce::String s; float done = -1.0f; auto colour = text;
        switch (phase)
        {
            case Phase::Rest: s = juce::String (Assistant::job.use) + " " + Assistant::job.play; colour = dim; break;
            case Phase::Listen: s = take.state == Take::Waiting ? juce::String ("Waiting for sound: press play in your project.") : juce::String (Assistant::job.noise > 0.0f ? "Measuring... " : "Listening... ") + juce::String (take.got / session.rate(), 1) + " / " + juce::String (Assistant::job.seconds, 0) + " s";
                done = (float) (take.got / (Assistant::job.seconds * session.rate())); break;
            case Phase::Work: s = "Rehearsing on your audio" + juce::String::repeatedString (".", 1 + (int) (juce::Time::getMillisecondCounter() / 300 % 3)); break;
            case Phase::Done: s = session.said; break;
        }
        if (done >= 0.0f) { auto bar = r.removeFromBottom (4).toFloat(); g.setColour (panelEdge); g.fillRect (bar); g.setColour (green); g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, done))); }
        g.setColour (colour); g.setFont (uiFont (12.5f)); g.drawFittedText (s, r, juce::Justification::centredLeft, 2, 0.8f);
    }

    // for the tests and the pictures of the manual
    void show (const juce::String& result) { session.said = result; phase = Phase::Done; refresh(); }

private:
    enum class Phase { Rest, Listen, Work, Done };
    void press()
    {
        if (phase == Phase::Work) return;
        if (phase == Phase::Listen)   // a second press ends the take early (or cancels it when there is too little)
        {
            auto& t = proc.visualTap.take;
            if (t.got > 2.0 * session.rate()) t.finish(); else { t.cancel(); phase = Phase::Rest; stopTimer(); refresh(); }
            return;
        }
        session.changes.clear(); session.listen(); phase = Phase::Listen; startTimerHz (15); refresh();
    }
    void timerCallback() override
    {
        if (phase == Phase::Listen && session.ready()) { phase = Phase::Work; startThread(); }
        else if (phase == Phase::Work && ! isThreadRunning()) { stopTimer(); session.finish(); phase = Phase::Done; }
        refresh();
    }
    void run() override { session.work(); }
    void refresh()
    {
        go.setButtonText (phase == Phase::Listen ? "STOP" : Assistant::job.name); go.setEnabled (phase != Phase::Work);
        compare.setVisible (phase == Phase::Done && ! session.changes.empty()); compare.setButtonText (session.isAfter ? "BEFORE" : "AFTER"); resized(); repaint();
    }
    Processor& proc; AssistSession<Processor, Assistant> session; Phase phase = Phase::Rest; juce::TextButton go, compare;
};
} // namespace xazaui
