// Offline renderer for measurements: clip_render <in.f32> <out.f32> <sampleRate> [key=value ...]
// Files are raw little-endian float32, interleaved stereo. Prints the latency in samples on stdout.
// Keys: input ceiling curve(0..4) knee asym os(0..4) adaa output mix delta match ms guard block
#include "../DSP/PrecisionClipEngine.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>

int main (int argc, char** argv)
{
    if (argc < 4) { std::fprintf (stderr, "usage: clip_render in.f32 out.f32 sampleRate [key=value...]\n"); return 2; }
    const double fs = std::atof (argv[3]);
    xaza::clip::Params p;
    int block = 512;
    for (int a = 4; a < argc; ++a)
    {
        const std::string kv = argv[a];
        const auto eq = kv.find ('=');
        if (eq == std::string::npos) continue;
        const auto k = kv.substr (0, eq);
        const double v = std::atof (kv.c_str() + eq + 1);
        if (k == "input") p.inputDb = v;
        else if (k == "ceiling") p.ceilingDb = v;
        else if (k == "curve") p.curve = (xaza::dsp::Curve) (int) v;
        else if (k == "knee") p.knee = v;
        else if (k == "asym") p.asymmetry = v;
        else if (k == "os") p.oversamplingIndex = (int) v;
        else if (k == "adaa") p.adaa = v != 0.0;
        else if (k == "output") p.outputDb = v;
        else if (k == "mix") p.mix = v;
        else if (k == "delta") p.delta = v != 0.0;
        else if (k == "match") p.gainMatch = v != 0.0;
        else if (k == "ms") p.stereo = v != 0.0 ? xaza::clip::StereoMode::MidSide : xaza::clip::StereoMode::LeftRight;
        else if (k == "guard") p.guard = v != 0.0;
        else if (k == "block") block = std::max (1, (int) v);
        else { std::fprintf (stderr, "unknown key %s\n", k.c_str()); return 2; }
    }
    std::ifstream in (argv[1], std::ios::binary);
    std::vector<float> data;
    in.seekg (0, std::ios::end);
    const auto bytes = (size_t) in.tellg();
    in.seekg (0);
    data.assign (bytes / sizeof (float), 0.0f);
    in.read (reinterpret_cast<char*> (data.data()), (std::streamsize) (data.size() * sizeof (float)));
    const int frames = (int) (data.size() / 2);
    std::vector<float> l ((size_t) frames), r ((size_t) frames);
    for (int i = 0; i < frames; ++i) { l[(size_t) i] = data[(size_t) (2 * i)]; r[(size_t) i] = data[(size_t) (2 * i + 1)]; }

    xaza::clip::Engine e;
    e.prepare (fs, block, 2);
    e.snapParams (p);
    for (int pos = 0; pos < frames; pos += block)
    {
        const int n = std::min (block, frames - pos);
        float* ch[2] = { l.data() + pos, r.data() + pos };
        e.process (ch, n);
    }
    for (int i = 0; i < frames; ++i) { data[(size_t) (2 * i)] = l[(size_t) i]; data[(size_t) (2 * i + 1)] = r[(size_t) i]; }
    std::ofstream out (argv[2], std::ios::binary);
    out.write (reinterpret_cast<const char*> (data.data()), (std::streamsize) (data.size() * sizeof (float)));
    std::cout << e.latency() << "\n";
    return 0;
}
