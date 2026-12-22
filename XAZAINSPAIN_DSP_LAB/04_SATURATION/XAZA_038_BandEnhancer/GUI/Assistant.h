// The job of this plug-in: WAKE THE DULL BANDS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "WAKE THE DULL BANDS", "Finds which of five ranges are asleep and wakes only those, with harmonics instead of volume.", "Play the track or the mix.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto sp = spectrum (r.in); const Balance b (sp); const double f[] = { 80, 250, 1000, 4000, 12000 }; String list; double was[5];
        for (int i = 0; i < 5; ++i) { was[i] = b.at (f[i] / 1.4, std::min (15000.0, f[i] * 1.4)); const bool real = sp.around (f[i], 1.0) > sp.total() - 55.0; const double g = real ? std::clamp (-0.7 * was[i], 0.0, 6.0) : 0.0; r.set ("f" + String (i + 1), f[i]); r.set ("g" + String (i + 1), g < 0.7 ? 0.0 : g); if (g >= 0.7) list << (list.isEmpty() ? "" : ", ") << hzText (f[i]) << " " << signedText (g); }
        r.set ("mode", 1); r.set ("width", 1.2); r.set ("mix", 100); if (list.isEmpty()) return "All five ranges are awake: none lies clearly below a typical finished mix."; r.match();
        const double add = added (r.excerpt(), r.render());
        return "Woke up " + list + ". The other bands stay at zero. What it adds lies " + dbText (-add, 0) + " below the sound, and the loudness is the same.";
    }
};
} // namespace xazaui
