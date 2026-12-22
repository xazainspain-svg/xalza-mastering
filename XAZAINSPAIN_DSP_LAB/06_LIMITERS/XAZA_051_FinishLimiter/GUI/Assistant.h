// The job of this plug-in: READY TO DELIVER. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "READY TO DELIVER", "Leaves the file safe for MP3 and streaming: no hidden overs, and the right dither.", "Play the loudest part.", 10.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const double was = loudness (r.excerpt()); r.set ("match", 0); double at = -0.3; for (double c = -1.0; c >= -2.5; c -= 0.1) { r.set ("ceiling", c); at = c; if (truePeak (r.render()) <= -1.0) break; }
        const bool keep = r.get ("wordlength") > 0.5; if (! keep) r.set ("wordlength", 1); const double floor = noiseFloor (r.in); const bool sixteen = r.get ("wordlength") > 2.5;
        r.set ("shaping", sixteen && floor < -60.0 ? 1 : 0); const auto out = r.render(); const double tp = truePeak (out);
        return "Ceiling " + dbText (at) + " leaves the true peak at " + dbText (tp, 2) + (tp <= -0.9 ? ", so conversion to MP3 or AAC should not clip. Dither " : ". That is still too hot for MP3 or AAC: lower the track by " + dbText (tp + 1.0) + ". Dither ") + r.text ("wordlength") + (sixteen && floor < -60.0 ? " with noise shaping for the quiet passages" : "") + (keep ? " (your choice)" : ", for a 24-bit master") + ". " + String (was, 1) + " -> " + String (loudness (out), 1) + " LUFS.";
    }
};
} // namespace xazaui
