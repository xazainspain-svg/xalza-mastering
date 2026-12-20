// XazaDSP Core - framework-independent preset format (plain text "id=value" lines, '#' comments).
// Plugins map it to their host state; the format is diffable and versioned by a "format=" line.
#pragma once
#include <map>
#include <sstream>
#include <string>

namespace xaza::dsp
{
struct Preset
{
    std::string name;
    int formatVersion = 1;
    std::map<std::string, double> values;

    std::string serialize() const
    {
        std::ostringstream o;
        o.precision (9);
        o << "# XAZAINSPAIN preset\nformat=" << formatVersion << "\nname=" << name << "\n";
        for (const auto& [k, v] : values) o << k << "=" << v << "\n";
        return o.str();
    }

    /** Returns false on malformed input; unknown keys are kept (forward compatibility). */
    static bool parse (const std::string& text, Preset& out)
    {
        Preset p;
        std::istringstream in (text);
        std::string line;
        bool sawFormat = false;
        while (std::getline (in, line))
        {
            if (! line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty() || line[0] == '#') continue;
            const auto eq = line.find ('=');
            if (eq == std::string::npos || eq == 0) return false;
            const auto key = line.substr (0, eq), val = line.substr (eq + 1);
            if (key == "name") { p.name = val; continue; }
            try
            {
                if (key == "format") { p.formatVersion = std::stoi (val); sawFormat = true; continue; }
                p.values[key] = std::stod (val);
            }
            catch (...) { return false; }
        }
        if (! sawFormat) return false;
        out = std::move (p);
        return true;
    }
};
} // namespace xaza::dsp
