// The job of this plug-in: SHINE, NOT HISS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "SHINE, NOT HISS", "Adds gloss up to the point where the S sounds would start to bite.", "Play the voice or the mix.", 8.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        const auto dry = r.excerpt(); const auto ds = spectrum (dry); const auto s = sibilance (dry); std::vector<bool> on = s.on; const bool sss = s.share > 0.01;
        auto rise = [&] (const Sound& x, double a, double b) { return spectrum (x).level (a, b) - ds.level (a, b); }; const double ref = sss ? levelWhere (dry, 4500.0, 9000.0, on) : 0.0;
        auto bite = [&] (const Sound& x) { return sss ? levelWhere (x, 4500.0, 9000.0, on) - ref : rise (x, 4500.0, 9000.0); };
        r.set ("mix", 100); r.set ("output", 0); r.set ("smooth", 65); r.set ("midair", 0); r.set ("sensitivity", std::clamp (percentile (frames (band (dry, 4000.0, 0.0), 10.0), 0.8), -60.0, 0.0));
        r.search ("highair", 0.0, 12.0, 4.0, [&] (const Sound& x) { return rise (x, 11000.0, 17000.0); }, 5);
        const double full = r.get ("highair"); double b = bite (r.render()); for (int i = 0; i < 6 && b > 2.0; ++i) { r.set ("highair", r.get ("highair") * 0.8); b = bite (r.render()); }
        if (b < 1.5) { r.search ("midair", 0.0, 6.0, 1.8, bite, 4); b = bite (r.render()); } const double up = rise (r.render(), 11000.0, 17000.0); r.match();
        return "High air " + r.text ("highair") + ", mid air " + r.text ("midair") + ": " + signedText (up) + " of gloss above 11 kHz, and " + (sss ? "the S sounds rise only " : "the 4.5 to 9 kHz zone rises only ") + dbText (std::max (0.0, b)) + (r.get ("highair") < full - 0.05 ? ". I held it back for them." : ".") ;
    }
};
} // namespace xazaui
