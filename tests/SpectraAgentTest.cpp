// End-to-end check of the SPECTRA reference agent: writes a bright reference file, plays a dull mix,
// runs the agent and verifies the match curve moves the mix towards the reference.
#include <JuceHeader.h>
#include "../plugins/Reference/Plugin.cpp"

static float tone (double t, float hiGain)
{
    // low + mid + high partials; hiGain sets the brightness
    return (float) (0.3 * std::sin (juce::MathConstants<double>::twoPi * 100.0 * t)
                  + 0.15 * std::sin (juce::MathConstants<double>::twoPi * 1000.0 * t)
                  + 0.1 * hiGain * std::sin (juce::MathConstants<double>::twoPi * 8000.0 * t));
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000.0;
    auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("xaza_ref.wav");
    {
        file.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (file), fs, 2, 24, {}, 0));
        juce::AudioBuffer<float> b (2, (int) fs * 10);
        juce::Random rnd (1);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const auto v = tone (i / fs, 4.0f) + 0.01f * (rnd.nextFloat() - 0.5f);   // +12 dB at 8 kHz
            b.setSample (0, i, v); b.setSample (1, i, v);
        }
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }

    ReferencePlugin p;
    p.setPlayConfigDetails (2, 2, fs, 512);
    p.prepareToPlay (fs, 512);
    p.loadReference (file);
    juce::AudioBuffer<float> b (2, 512);
    juce::MidiBuffer midi;
    juce::Random rnd (2);
    int64_t n = 0;
    for (int k = 0; k < 900; ++k)   // ~10 s of mix
    {
        for (int i = 0; i < 512; ++i, ++n)
        {
            const auto v = tone (n / fs, 1.0f) + 0.01f * (rnd.nextFloat() - 0.5f);
            b.setSample (0, i, v); b.setSample (1, i, v);
        }
        p.processBlock (b, midi);
    }
    for (int i = 0; i < 100 && ! p.getReference().valid; ++i) juce::Thread::sleep (50);
    const auto report = p.applyReference();
    for (auto& l : report) std::printf ("  agent: %s\n", l.toRawUTF8());

    // with 100 % match the 8 kHz partial should come up by roughly the clamp (6 dB) relative to 1 kHz
    if (auto* m = p.state.getParameter ("match")) m->setValueNotifyingHost (1.0f);
    const auto boost8k = p.getMatchAt (8000.0f), boost1k = p.getMatchAt (1000.0f);
    const bool ok = boost8k - boost1k > 4.0f;
    std::printf ("[%s] agent: match curve 8 kHz vs 1 kHz %+.2f dB\n", ok ? "PASS" : "FAIL", boost8k - boost1k);
    file.deleteFile();
    return ok ? 0 : 1;
}
