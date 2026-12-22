// The job of this plug-in: ROOM IN TIME. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "ROOM IN TIME", "Sets pre-delay and decay as parts of the beat, so the reverb breathes with the song.", "Play the beat or the full song.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const double bpm = tempo (r.in); if (bpm <= 0.0) return "I hear no steady beat in this passage. Play a part with drums, then use it on any track of the song."; const double beat = 60000.0 / bpm;
        double pre = beat / 16.0; if (pre < 14.0) pre *= 2.0; double beats = 4.0; while (beats * beat > 3200.0) beats *= 0.5; while (beats * beat < 1100.0) beats *= 2.0;
        r.set ("predelay", pre); r.set ("decay", (beats * beat - pre) / 1000.0); r.set ("lowCut", std::max (r.get ("lowCut"), 120.0));
        return String (bpm, 1) + " BPM. Pre-delay " + msText (pre) + (pre < beat / 12.0 ? " (1/64)" : " (1/32)") + " and decay " + r.text ("decay") + ": the tail ends exactly " + num (beats, 0) + (beats > 1.0 ? " beats" : " beat") + " later. Low cut " + r.text ("lowCut") + " keeps the kick dry.";
    }
};
} // namespace xazaui
