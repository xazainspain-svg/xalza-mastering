// Renders the real XAZA TUNE editor (LIVE and GRAPH views) with a synthetic singer running
// through the real processor.   XazaTuneSnapshot <live.png> <graph.png>
#include "../Plugin.cpp"

struct FakePlayHead : juce::AudioPlayHead
{
    double seconds = 0.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setIsPlaying (true);
        p.setTimeInSeconds (seconds);
        p.setTimeInSamples ((int64_t) (seconds * 48000.0));
        return p;
    }
};

static void save (juce::Component& c, const char* path)
{
    const auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (path));
    f.deleteFile();
    juce::FileOutputStream s (f);
    juce::PNGImageFormat().writeImageToStream (img, s);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double sr = 48000.0;
    TunePlugin p;
    FakePlayHead ph;
    p.setPlayHead (&ph);
    p.setPlayConfigDetails (2, 2, sr, 480);
    p.setParam ("scale", 1.0f);          // C major
    p.setParam ("retune", 25.0f);
    p.setParam ("humanize", 30.0f);
    p.setParam ("capture", 1.0f);
    p.prepareToPlay (sr, 480);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditorIfNeeded());
    auto* te = dynamic_cast<TuneEditor*> (ed.get());

    // a slightly out-of-tune melody with natural vibrato and scoops: C4 E4 G4 A4 G4 E4 D4 C4
    const int notes[] = { 60, 64, 67, 69, 67, 64, 62, 60 };
    const float detune[] = { 22, -30, 15, -18, 35, -12, 28, -25 };
    double phase = 0.0;
    juce::AudioBuffer<float> b (2, 480);
    juce::MidiBuffer midi;
    int64_t n = 0;
    const auto noteLen = (int64_t) (0.55 * sr);
    for (int blk = 0; blk < (int) (8 * 0.55 * sr / 480) + 20; ++blk)
    {
        for (int i = 0; i < 480; ++i, ++n)
        {
            const auto k = (int) juce::jmin<int64_t> (7, n / noteLen);
            const auto t = (double) (n % noteLen) / sr;
            const auto gap = t > 0.5;
            const auto scoop = -80.0 * std::exp (-t * 18.0);
            const auto vib = 30.0 * std::sin (6.28318 * 5.2 * t) * juce::jlimit (0.0, 1.0, (t - 0.15) * 4.0);
            const auto hz = 440.0 * std::pow (2.0, ((notes[k] - 69) + (detune[k] + scoop + vib) / 100.0) / 12.0);
            phase += hz / sr;
            phase -= std::floor (phase);
            double x = 0;
            for (int h = 1; h < 30; ++h) x += std::sin (6.28318530718 * h * phase) / (h * 1.3);
            const auto env = gap ? 0.0 : 0.25 * juce::jmin (1.0, t * 40.0);
            b.setSample (0, i, (float) (x * env));
            b.setSample (1, i, (float) (x * env));
        }
        p.processBlock (b, midi);
        ph.seconds += 480.0 / sr;
        if (blk % 4 == 0) { te->getScreen().tick(); te->tick(); }
    }
    for (int i = 0; i < 4; ++i) te->getScreen().tick();
    save (*ed, argc > 1 ? argv[1] : "tune_live.png");

    p.setParam ("capture", 0.0f);
    te->showView (1);
    te->getScreen().tick();
    te->getScreen().correctAll();
    for (int i = 0; i < 30; ++i) te->getScreen().tick();
    save (*ed, argc > 2 ? argv[2] : "tune_graph.png");
    std::printf ("graph frames %d, latency %d\n", p.engine.graph.numFrames(), p.getLatencySamples());
    p.editorBeingDeleted (ed.get());
    return 0;
}
