// Renders the real plugin editors with audio running through the real processors.
//   XazaLimitSnapshot <out.png> [full.png]     XazaScopeSnapshot <out.png>
#include <JuceHeader.h>
#if XAZA_SNAPSHOT_LIMIT
 #include "../plugins/Limiter/Source/PluginEditor.h"
#elif XAZA_SNAPSHOT_SCOPE
 #include "../plugins/Meter/Source/PluginEditor.h"
#endif
// Built twice: once against each plugin's shared code (XAZA_SNAPSHOT_LIMIT or XAZA_SNAPSHOT_SCOPE)
juce::AudioProcessor* createPluginFilter();

static float outPeak = 0.0f;
static bool allFinite = true;

static void feed (juce::AudioProcessor& p, int64_t& n, int blocks)
{
    const double fs = 48000.0;
    juce::AudioBuffer<float> b (2, 800);
    juce::MidiBuffer midi;
    juce::Random rnd (3);
    for (int k = 0; k < blocks; ++k)
    {
        for (int i = 0; i < b.getNumSamples(); ++i, ++n)
        {
            const auto t = (double) n / fs, beat = 60.0 / 124.0, tb = std::fmod (t, beat);
            const auto kick = 0.9 * std::exp (-tb * 25.0) * std::sin (juce::MathConstants<double>::twoPi * (50.0 + 120.0 * std::exp (-tb * 40.0)) * tb);
            const auto bass = 0.3 * std::sin (juce::MathConstants<double>::twoPi * 55.0 * t);
            const auto pad = 0.08 * std::sin (juce::MathConstants<double>::twoPi * 220.0 * t);
            const auto hat = (rnd.nextFloat() * 2.0f - 1.0f) * 0.15 * std::exp (-std::fmod (t, beat * 0.5) * 60.0);
            b.setSample (0, i, (float) (kick + bass + pad + hat));
            b.setSample (1, i, (float) (kick + bass - pad * 0.5 + hat));
        }
        p.processBlock (b, midi);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const auto v = b.getSample (c, i);
                allFinite = allFinite && std::isfinite (v);
                outPeak = std::max (outPeak, std::abs (v));
            }
        if (auto* ed = p.getActiveEditor())
            for (auto* deck : ed->getChildren())
                if (auto* d = dynamic_cast<xalza::VisualDeck*> (deck))
                    d->engine.tick (1.0f / 60.0f);
    }
}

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
    int64_t n = 0;
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
    p->setPlayConfigDetails (2, 2, 48000.0, 800);
    p->prepareToPlay (48000.0, 800);
   #if XAZA_SNAPSHOT_LIMIT
    if (auto* in = p->getParameters()[0]) in->setValueNotifyingHost (0.4f);   // drive into the limiter
   #endif
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditorIfNeeded());
    if (const auto* sc = std::getenv ("XAZA_SNAPSHOT_SCALE"))   // window resized by the user
    {
        const auto s = juce::String (sc).getFloatValue();
        const auto w0 = ed->getWidth(), h0 = ed->getHeight();
        if (auto* c = ed->getConstrainer()) c->setBoundsForComponent (ed.get(), { 0, 0, juce::roundToInt (w0 * s), juce::roundToInt (h0 * s) }, false, false, true, true);
        else ed->setSize (juce::roundToInt (w0 * s), juce::roundToInt (h0 * s));
        // the size must come back with the plugin state
        juce::MemoryBlock mb; p->getStateInformation (mb);
        std::unique_ptr<juce::AudioProcessor> q (createPluginFilter());
        q->setStateInformation (mb.getData(), (int) mb.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> e2 (q->createEditorIfNeeded());
        std::printf ("resized %dx%d -> %dx%d, reopened at %dx%d\n", w0, h0, ed->getWidth(), ed->getHeight(), e2->getWidth(), e2->getHeight());
        q->editorBeingDeleted (e2.get());
    }
    xalza::VisualDeck* deck = nullptr;
    for (auto* c : ed->getChildren())
        if (auto* d = dynamic_cast<xalza::VisualDeck*> (c)) deck = d;
   #if XAZA_SNAPSHOT_SCOPE
    deck->engine.setMode (xalza::VisualEngine::toroidalField);
   #endif
    feed (*p, n, 300);
    save (*ed, argc > 1 ? argv[1] : "snapshot.png");
    if (argc > 2)
    {
        deck->engine.setMode (xalza::VisualEngine::signature);
        deck->setFullScreen (true);
        feed (*p, n, 200);
        save (*ed, argv[2]);
        deck->setFullScreen (false);
    }
    if (argc > 3)   // 3D spectrum with the controls drawer open
    {
        deck->setMenuOpen (true);
        deck->engine.setMode (xalza::VisualEngine::spectrum3D);
        feed (*p, n, 300);
        save (*ed, argv[3]);
    }
    if (argc > 4)   // Process view (what the plugin does to the audio)
    {
        deck->setMenuOpen (false);
        deck->engine.setMode (xalza::VisualEngine::process);
        feed (*p, n, 300);
        save (*ed, argv[4]);
    }
    std::printf ("%s: latency %d, output peak %.2f dBFS, finite %s\n", p->getName().toRawUTF8(), p->getLatencySamples(),
                 juce::Decibels::gainToDecibels (outPeak, -100.0f), allFinite ? "yes" : "NO");
    p->editorBeingDeleted (ed.get());
    return allFinite ? 0 : 1;
}
