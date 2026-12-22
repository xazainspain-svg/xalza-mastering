// The job of this plug-in: READ THE SOURCE. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "READ THE SOURCE", "Works out what it is hearing and sets style, times and threshold for it.", "Play the track on its own.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto k = kind (r.in); struct Recipe { int style; double ratio, knee, attack, release, look, hpf, grip; };
        const Recipe all[] = { { 2, 3, 8, 6, 120, 1, 100, 4 }, { 3, 4, 6, 25, 220, 0, 0, 4 }, { 4, 4, 3, 25, 90, 0, 70, 3.5 }, { 1, 2, 10, 30, 250, 0, 90, 2 } }; const auto& c = all[(size_t) k];
        const auto dry = r.excerpt(); const double top = percentile (frames (dry, 10.0), 0.97); r.set ("style", c.style); r.set ("ratio", c.ratio); r.set ("knee", c.knee); r.set ("attack", c.attack);
        r.set ("release", c.release); r.set ("lookahead", c.look); r.set ("scHpf", c.hpf); r.set ("scLpf", 0); r.set ("range", 60); r.set ("audition", 0); r.set ("autoGain", 0); r.set ("output", 0);
        r.set ("mix", 100);
        const double is = r.search ("threshold", top - 30.0, std::min (0.0, top + 3.0), c.grip, [&] (const Sound& s) { return grip (dry, s).mean; }); r.match();
        return "I hear " + String (kindName (k)) + ". Style " + r.text ("style") + ", ratio " + num (c.ratio, 0) + ":1, attack " + r.text ("attack") + ", release " + r.text ("release") + ": " + dbText (is) + " of compression, same loudness.";
    }
};
} // namespace xazaui
