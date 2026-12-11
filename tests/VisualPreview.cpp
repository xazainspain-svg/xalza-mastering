// Offline check of the visual engine: feeds a synthetic track through an AudioTap, runs every mode
// for a few seconds of simulated frames and writes a contact sheet PNG plus timing figures.
//   XalzaVisualPreview <out.png>
#include <xalza_core/xalza_core.h>
#include <cstdio>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    xalza::XalzaLookAndFeel lnf;
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf);

    const double fs = 48000.0;
    xalza::AudioTap input, output;
    input.setSampleRate (fs);
    output.setSampleRate (fs);

    // synthetic track: 124 BPM kick, bass line, chord pad (wide stereo), hi-hats
    int64_t n = 0;
    juce::Random noise (1);
    auto render = [&] (juce::AudioBuffer<float>& b)
    {
        for (int i = 0; i < b.getNumSamples(); ++i, ++n)
        {
            const auto t = (double) n / fs, beat = 60.0 / 124.0;
            const auto tb = std::fmod (t, beat), t8 = std::fmod (t, beat * 0.5);
            const auto kick = 0.8 * std::exp (-tb * 25.0) * std::sin (juce::MathConstants<double>::twoPi * (50.0 + 120.0 * std::exp (-tb * 40.0)) * tb);
            const auto bassF = (std::fmod (t, beat * 8) < beat * 4) ? 55.0 : 73.4;
            const auto bass = 0.25 * std::sin (juce::MathConstants<double>::twoPi * bassF * t) * (1.0 - std::exp (-tb * 8.0));
            const auto padL = 0.06 * (std::sin (juce::MathConstants<double>::twoPi * 220.0 * t) + std::sin (juce::MathConstants<double>::twoPi * 277.2 * t * 1.002));
            const auto padR = 0.06 * (std::sin (juce::MathConstants<double>::twoPi * 329.6 * t) + std::sin (juce::MathConstants<double>::twoPi * 277.2 * t * 0.998));
            const auto hat = (noise.nextFloat() * 2.0f - 1.0f) * 0.15 * std::exp (-t8 * 60.0);
            b.setSample (0, i, (float) (kick + bass + padL + hat));
            b.setSample (1, i, (float) (kick + bass + padR + hat * 0.8));
        }
    };

    xalza::VisualEngine engine;
    engine.setSize (640, 360);
    float gr = 0.0f;
    engine.setSources ({ &input, &output, [&]
    {
        xalza::MeterSnapshot m;
        m.lufsM = -10.0f + 2.0f * std::sin ((float) n / 48000.0f); m.lufsS = -11.0f; m.lufsI = -11.2f; m.lra = 4.1f;
        m.truePeakDb = -1.2f + 0.5f * std::sin ((float) n / 9000.0f); m.truePeakMaxDb = -0.9f; m.ceilingDb = -1.0f;
        m.gainReductionDb = gr; m.hasGainReduction = true;
        return m;
    } });

    const int cols = 4, rows = (xalza::VisualEngine::numModes + cols - 1) / cols;
    const int tw = 640, th = 360;
    juce::Image sheet (juce::Image::RGB, cols * tw, rows * th, true);
    juce::Graphics sg (sheet);

    juce::AudioBuffer<float> b (2, 800);   // 60 fps
    double worstMs = 0, totalMs = 0; int frames = 0;
    for (int m = 0; m < xalza::VisualEngine::numModes; ++m)
    {
        engine.setMode (m);
        engine.settings.density = 0.6f;
        for (int frame = 0; frame < 150; ++frame)   // 2.5 s
        {
            render (b);
            input.push (b);
            b.applyGain (0.8f);
            gr = -3.0f * (float) std::abs (std::sin ((double) n / 12000.0));
            output.push (b);
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            engine.tick (1.0f / 60.0f);
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
            if (frame > 10) { worstMs = juce::jmax (worstMs, ms); totalMs += ms; ++frames; }
        }
        const auto snap = engine.createComponentSnapshot (engine.getLocalBounds(), true, 1.0f);
        sg.drawImageAt (snap, (m % cols) * tw, (m / cols) * th);
        std::printf ("%-18s render scale %.2f\n", xalza::VisualEngine::modeName (m), engine.getRenderScale());
    }
    std::printf ("frame time: avg %.2f ms, worst %.2f ms (%d frames)\n", totalMs / frames, worstMs, frames);

    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "visual_modes.png"));
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat().writeImageToStream (sheet, stream);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    return 0;
}
