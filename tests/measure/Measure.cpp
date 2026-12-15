#include <JuceHeader.h>
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
// env XAZA_SC=key.wav feeds the external sidechain bus; XAZA_BPM=tempo runs a playing transport
struct FixedPlayHead : juce::AudioPlayHead
{
    double bpm = 120.0, sr = 48000.0; juce::int64 sample = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setIsPlaying (true);
        p.setTimeInSamples (sample);
        p.setPpqPosition ((double) sample / sr * bpm / 60.0);
        return p;
    }
};
// usage: measure in.wav out.wav block id=v | id=a:b (step at half) | id=a~b (linear ramp over file)
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 4) { std::puts ("usage"); return 1; }
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (juce::File (argv[1])));
    if (! rd) { std::puts ("bad input"); return 1; }
    const int ch = (int) rd->numChannels, N = (int) rd->lengthInSamples, block = std::atoi (argv[3]);
    const double sr = rd->sampleRate;
    juce::AudioBuffer<float> io (ch, N); rd->read (&io, 0, N, 0, true, true);
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
    juce::AudioBuffer<float> sc;
    if (const auto* scPath = std::getenv ("XAZA_SC"))
    {
        std::unique_ptr<juce::AudioFormatReader> sr2 (fm.createReaderFor (juce::File (scPath)));
        if (! sr2) { std::puts ("bad sidechain"); return 1; }
        sc.setSize ((int) sr2->numChannels, N);
        sc.clear();
        sr2->read (&sc, 0, juce::jmin (N, (int) sr2->lengthInSamples), 0, true, true);
        auto layout = p->getBusesLayout();
        layout.getMainInputChannelSet() = juce::AudioChannelSet::canonicalChannelSet (ch);
        layout.getMainOutputChannelSet() = juce::AudioChannelSet::canonicalChannelSet (ch);
        if (layout.inputBuses.size() < 2 || ! p->setBusesLayout ([&] { layout.inputBuses.getReference (1) = juce::AudioChannelSet::canonicalChannelSet (sc.getNumChannels()); return layout; }()))
        { std::puts ("no sidechain bus"); return 1; }
        p->setRateAndBufferSizeDetails (sr, block);
    }
    else
        p->setPlayConfigDetails (ch, ch, sr, block);
    FixedPlayHead playHead;
    playHead.sr = sr;
    if (const auto* bpm = std::getenv ("XAZA_BPM")) { playHead.bpm = std::atof (bpm); p->setPlayHead (&playHead); }
    juce::AudioBuffer<float> work (ch + sc.getNumChannels(), block);
    struct Auto { juce::RangedAudioParameter* prm; float a, b; int kind; };
    std::vector<Auto> autos;
    for (int i = 4; i < argc; ++i)
    {
        juce::String a (argv[i]); auto id = a.upToFirstOccurrenceOf ("=", false, false), v = a.fromFirstOccurrenceOf ("=", false, false);
        juce::RangedAudioParameter* prm = nullptr;
        for (auto* q : p->getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q)) if (r->paramID == id) prm = r;
        if (! prm) { std::printf ("unknown param %s\n", id.toRawUTF8()); for (auto* q : p->getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q)) std::printf ("  %s\n", r->paramID.toRawUTF8()); return 1; }
        if (v == "__min") v = juce::String (prm->getNormalisableRange().start);   // extreme-value sweep
        if (v == "__max") v = juce::String (prm->getNormalisableRange().end);
        int kind = v.contains (":") ? 1 : v.contains ("~") ? 2 : 0;
        float x = v.upToFirstOccurrenceOf (kind == 2 ? "~" : ":", false, false).getFloatValue();
        float y = kind ? v.fromFirstOccurrenceOf (kind == 2 ? "~" : ":", false, false).getFloatValue() : x;
        prm->setValueNotifyingHost (prm->convertTo0to1 (x));
        autos.push_back ({ prm, x, y, kind });
    }
    p->prepareToPlay (sr, block);
    juce::MidiBuffer midi;
    double cpuSeconds = 0.0;
    for (int pos = 0; pos < N; pos += block)
    {
        const int n = juce::jmin (block, N - pos);
        for (auto& a : autos)
        {
            if (a.kind == 1 && pos >= N / 2) a.prm->setValueNotifyingHost (a.prm->convertTo0to1 (a.b));
            if (a.kind == 2) a.prm->setValueNotifyingHost (a.prm->convertTo0to1 (a.a + (a.b - a.a) * (float) pos / (float) N));
        }
        juce::AudioBuffer<float> view (io.getArrayOfWritePointers(), ch, pos, n);
        playHead.sample = pos;
        const auto t0 = juce::Time::getHighResolutionTicks();
        if (sc.getNumChannels() > 0)
        {
            juce::AudioBuffer<float> w (work.getArrayOfWritePointers(), work.getNumChannels(), 0, n);
            for (int c = 0; c < ch; ++c) w.copyFrom (c, 0, io, c, pos, n);
            for (int c = 0; c < sc.getNumChannels(); ++c) w.copyFrom (ch + c, 0, sc, c, pos, n);
            p->processBlock (w, midi);
            for (int c = 0; c < ch; ++c) io.copyFrom (c, pos, w, c, 0, n);
        }
        else
            p->processBlock (view, midi);
        cpuSeconds += juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
        if (std::getenv ("XAZA_RT") != nullptr)   // pace like a live host (background IR loads get their time)
            juce::Thread::sleep ((int) (1000.0 * n / sr));
        if (std::getenv ("XAZA_AG_DEBUG") != nullptr && (pos / block) % (int) (sr / block) == 0)
            if (auto* pb = dynamic_cast<xalza::PluginBase*> (p.get()))
                std::printf ("t %.1f s autoGain %.2f dB\n", pos / sr, pb->getAutoGainDb());
    }
    std::printf ("latency %d\n", p->getLatencySamples());
    std::printf ("cpu %.3f %% of realtime\n", 100.0 * cpuSeconds / (N / sr));
    if (auto* pb = dynamic_cast<xalza::PluginBase*> (p.get()))
        std::printf ("meter lufsI %.3f tpmax %.3f\n", pb->outputLoudness.getIntegrated(), pb->outputMeter.getMaxDb());
    juce::File out (argv[2]); out.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (out), sr, (unsigned) ch, 32, {}, 0));
    w->writeFromAudioSampleBuffer (io, 0, N);
    return 0;
}
