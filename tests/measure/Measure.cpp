#include <JuceHeader.h>
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();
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
    p->setPlayConfigDetails (ch, ch, sr, block);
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
        const auto t0 = juce::Time::getHighResolutionTicks();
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
