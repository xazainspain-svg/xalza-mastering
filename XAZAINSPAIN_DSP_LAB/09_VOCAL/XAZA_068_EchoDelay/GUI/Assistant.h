// The job of this plug-in: LOCK TO THE GROOVE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "LOCK TO THE GROOVE", "Finds the tempo by ear, for songs without a grid, and tunes the echoes to it.", "Play the drums or the whole song.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        double bpm = tempo (r.in); if (bpm <= 0.0) return "I hear no steady beat in this passage. Play a part with drums; the echo times stay as they were."; const double beat = 60000.0 / bpm;
        r.set ("sync", 0); r.set ("timeL", beat * 0.75); r.set ("timeR", beat * 0.5); r.set ("mode", 1); r.set ("ducking", std::max (30.0, r.get ("ducking")));
        const double fb = 100.0 * std::pow (10.0, -30.0 / 20.0 / (8.0 / 0.75)); r.set ("feedback", fb);
        return String (bpm, 1) + " BPM. Left " + msText (beat * 0.75) + " (dotted eighth), right " + msText (beat * 0.5) + " (eighth). Feedback " + r.text ("feedback") + " lets the echoes fade 30 dB in two bars, and ducking keeps them behind the voice.";
    }
};
} // namespace xazaui
