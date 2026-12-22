// The job of this plug-in: KEEP MY TONE, FIX THE BUMPS. Listens, rehearses with its own engine, sets the controls. See 00_CORE/ui/XazaAssist.h.
#pragma once
#include "XazaAssist.h"

namespace xazaui
{
struct Assistant
{
    static constexpr Job job { "KEEP MY TONE, FIX THE BUMPS", "Learns how dark or bright your mix is and smooths only what departs from that.", "Play the full mix.", 12.0 };

    template <class Rehearsal> static juce::String solve (Rehearsal& r)
    {
        using namespace xaza::ear; using juce::String;
        auto line = [] (const Sound& s) { const auto sp = spectrum (s); double sx = 0, sy = 0, sxx = 0, sxy = 0, n = 0; std::vector<std::pair<double, double>> p; for (double f = 60.0; f < 12000.0; f *= 1.2599) { const double x = std::log2 (f), y = sp.around (f) - db (f); p.push_back ({ x, y }); sx += x; sy += y; sxx += x * x; sxy += x * y; ++n; } const double k = (n * sxy - sx * sy) / (n * sxx - sx * sx), c = (sy - k * sx) / n; double e = 0; for (const auto& q : p) e += std::abs (q.second - k * q.first - c); return std::pair (k, e / n); };
        const auto a = line (r.in); r.set ("tilt", a.first); r.set ("amount", 60); r.set ("speed", 4); r.set ("resolution", 0.67); r.set ("boost", 3); r.set ("cut", 5); r.set ("hold", 0); r.set ("mix", 100);
        r.set ("gate", std::clamp (rms (r.in) - 25.0, -80.0, -20.0)); const auto z = line (r.renderAll()); r.match();
        return "Your mix falls " + String (-a.first, 1) + " dB per octave" + (a.first > -3.2 ? " (bright)" : a.first < -5.5 ? " (dark)" : "") + "; the tilt now follows that. Bumps around that line: " + dbText (a.second) + " before, " + dbText (z.second) + " now.";
    }
};
} // namespace xazaui
