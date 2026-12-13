#include <JuceHeader.h>
using namespace xalza;

/** XAZA REFERENCE: reference-matching agent. Learns the long-term spectrum, loudness, dynamics (PLR)
    and width of the mix, analyses a reference track on a worker thread, then applies a tonal match
    curve (+-6 dB, 1/3-octave smoothed) and reports what to change in loudness, dynamics and width. */
class ReferencePlugin : public SpectralPluginBase
{
public:
    static constexpr int points = SpectralShaper::displayPoints;

    ReferencePlugin() : SpectralPluginBase (layout()) { formats.registerBasicFormats(); }
    ~ReferencePlugin() override { pool.removeAllJobs (true, 4000); }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout l;
        l.add (floatParam ("match", "Match", 0.0f, 100.0f, 0.0f, "%", 0));
        addOutput (l);
        return l;
    }

    void prepareDsp (double sr, int block, int ch) override
    {
        SpectralPluginBase::prepareDsp (sr, block, ch);
        loadMatchCurveFromState();
        inputLoudness.prepare (sr, ch);
    }

    void configure (SpectralShaper::Settings& s) override { s.match = param ("match") * 0.01f; }
    void analyseInput (const juce::AudioBuffer<float>& b) override { learnInput (b); }

    // ---- reference agent -----------------------------------------------------------------------
    struct Profile
    {
        std::array<float, points> spectrumDb {};
        float lufs = -100.0f, peakDb = -100.0f, sideDb = -100.0f;   // side energy relative to mid
        bool valid = false;
        juce::String name;
    };

    /** Message thread: analyse a reference file on the worker thread. */
    void loadReference (const juce::File& file)
    {
        {
            const juce::SpinLock::ScopedLockType lock (refLock);
            refStatus = "Analysing " + file.getFileName() + "...";
        }
        pool.addJob ([this, file]
        {
            auto p = analyseFile (file);   // worker thread: file IO and FFT, never the audio thread
            const juce::SpinLock::ScopedLockType lock (refLock);
            reference = p;
            refStatus = p.valid ? juce::String() : "Could not read " + file.getFileName();
        });
    }

    /** Current match curve value (dB, before the Ref match amount) at a frequency. */
    float getMatchAt (float hz) const noexcept
    {
        const auto pos = std::log2 (juce::jlimit (20.0f, 20000.0f, hz) / 20.0f) / std::log2 (1000.0f) * (points - 1);
        return shaper.getMatchCurve (juce::jlimit (0, points - 1, (int) std::round (pos)));
    }

    Profile getReference() const { const juce::SpinLock::ScopedLockType lock (refLock); return reference; }
    juce::String getRefStatus() const { const juce::SpinLock::ScopedLockType lock (refLock); return refStatus; }

    Profile getMixProfile() const
    {
        Profile p;
        p.valid = shaper.getLearntFrames() > 50;
        for (int i = 0; i < points; ++i) p.spectrumDb[(size_t) i] = shaper.getLearntDb (i);
        p.lufs = inputLoudness.getIntegrated();
        p.peakDb = juce::Decibels::gainToDecibels (mixPeak.load(), -100.0f);
        const auto mE = mixMid.load(), sE = mixSide.load();
        p.sideDb = juce::jmax (-40.0f, (float) (10.0 * std::log10 ((sE + 1.0e-12) / (mE + 1.0e-12))));   // -40 = mono
        return p;
    }

    void resetLearning()
    {
        shaper.resetLearning();
        resetLoudness = true;
    }

    // ---- Claude Link: the reference agent, driven by Claude ------------------------------------
    juce::StringArray linkActions() const override
    {
        return { "load_reference", "learn_mix", "match_reference", "reference_status" };
    }

    juce::var runLinkAction (const juce::String& name, const juce::var& args) override
    {
        auto profile = [] (const Profile& p)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("valid", p.valid);
            o->setProperty ("name", p.name);
            o->setProperty ("lufs", p.lufs);
            o->setProperty ("peak_db", p.peakDb);
            o->setProperty ("side_db", p.sideDb);
            return juce::var (o);
        };
        auto* o = new juce::DynamicObject();
        if (name == "load_reference")
        {
            const juce::File f (args["path"].toString());
            if (! juce::File::isAbsolutePath (args["path"].toString()) || ! f.existsAsFile())
            {
                o->setProperty ("error", "path must be an existing audio file (absolute path)");
                return juce::var (o);
            }
            loadReference (f);
            o->setProperty ("status", "analysing; poll reference_status");
        }
        else if (name == "learn_mix")
        {
            resetLearning();
            o->setProperty ("status", "learning: play the mix from the start for at least a few seconds");
        }
        else if (name == "match_reference")
        {
            juce::Array<juce::var> lines;
            for (auto& l : applyReference()) lines.add (l);
            o->setProperty ("report", lines);
        }
        o->setProperty ("reference", profile (getReference()));
        o->setProperty ("mix", profile (getMixProfile()));
        o->setProperty ("reference_status", getRefStatus());
        return juce::var (o);
    }

    /** Message thread: compare and move the mix towards the reference. Returns the report. */
    juce::StringArray applyReference()
    {
        const auto ref = getReference(), mix = getMixProfile();
        juce::StringArray report;
        if (! ref.valid)  { report.add ("Load a reference first."); return report; }
        if (! mix.valid)  { report.add ("Play the mix for a few seconds first."); return report; }

        // 1. tonal match: difference of the long-term spectra, loudness-normalised, ~1/3 octave smoothed
        std::array<float, points> diff {}, curve {};
        double sum = 0; int count = 0;
        for (int i = 0; i < points; ++i)
        {
            diff[(size_t) i] = (mix.spectrumDb[(size_t) i] < -90.0f || ref.spectrumDb[(size_t) i] < -90.0f)
                                 ? 0.0f : ref.spectrumDb[(size_t) i] - mix.spectrumDb[(size_t) i];
            const auto hz = 20.0f * std::pow (1000.0f, (float) i / (points - 1));
            if (hz > 100.0f && hz < 10000.0f) { sum += diff[(size_t) i]; ++count; }
        }
        const auto mean = (float) (sum / juce::jmax (1, count));
        float maxAbs = 0.0f;
        for (int i = 0; i < points; ++i)
        {
            float acc = 0.0f; int nAcc = 0;
            for (int j = juce::jmax (0, i - 2); j <= juce::jmin (points - 1, i + 2); ++j) { acc += diff[(size_t) j] - mean; ++nAcc; }
            curve[(size_t) i] = juce::jlimit (-6.0f, 6.0f, acc / (float) nAcc);
            maxAbs = juce::jmax (maxAbs, std::abs (curve[(size_t) i]));
        }
        shaper.setMatchCurve (curve);
        saveMatchCurveToState (curve, ref.name);
        setParam ("match", 70.0f);
        report.add ("EQ match applied (max " + juce::String (maxAbs, 1) + " dB, 70 %).");

        // 2. dynamics: peak-to-loudness ratio
        const auto plrRef = ref.peakDb - ref.lufs, plrMix = mix.peakDb - mix.lufs;
        if (mix.lufs > -70.0f && ref.lufs > -70.0f)
        {
            const auto dPlr = plrRef - plrMix;
            if (dPlr > 1.0f)       report.add ("Mix is " + juce::String (dPlr, 1) + " dB more squashed: use XAZA EXPAND (Restore ~" + juce::String (juce::jmin (100.0f, dPlr * 15.0f), 0) + " %).");
            else if (dPlr < -1.0f) report.add ("Mix is " + juce::String (-dPlr, 1) + " dB more dynamic: compress or limit harder.");
            else                    report.add ("Dynamics already close (PLR within 1 dB).");

            const auto dLufs = ref.lufs - mix.lufs;
            report.add ("Loudness: ref " + juce::String (ref.lufs, 1) + " LUFS, mix " + juce::String (mix.lufs, 1)
                        + " (" + (dLufs >= 0 ? "+" : "") + juce::String (dLufs, 1) + " dB in the limiter).");
        }

        // 3. width
        const auto dSide = ref.sideDb - mix.sideDb;
        if (dSide < -2.0f)      report.add ("Mix is wider than the ref (" + juce::String (-dSide, 1) + " dB side): try XAZA STEREOFIX or XAZA STEREO.");
        else if (dSide > 2.0f)  report.add ("Mix is narrower than the ref (" + juce::String (dSide, 1) + " dB side): widen with XAZA STEREO.");
        else                    report.add ("Width close to the ref.");
        return report;
    }

    std::unique_ptr<juce::Component> createExtraPanel (juce::String& name, int& weight) override;

    std::vector<Preset> factoryPresets() const override
    {
        return {
            { "Light Match 30%", { { "match", 30.0f } } },
            { "Medium Match 60%", { { "match", 60.0f } } },
            { "Full Match", { { "match", 100.0f } } },
        };
    }

    EditorSpec editorSpec() const override
    {
        return { "Reference", "Reference matching agent", { { "Output", { "match", "delta", "mix", "output", "latency" } } },
                 false, VisualEngine::equalizer };
    }

    void setStateInformation (const void* data, int size) override
    {
        PluginBase::setStateInformation (data, size);
        loadMatchCurveFromState();
    }

private:
    void setParam (const char* id, float v)
    {
        if (auto* p = state.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    }

    void saveMatchCurveToState (const std::array<float, points>& c, const juce::String& refName)
    {
        juce::StringArray s;
        for (auto v : c) s.add (juce::String (v, 2));
        state.state.setProperty ("matchCurve", s.joinIntoString (" "), nullptr);
        state.state.setProperty ("refName", refName, nullptr);
    }

    void loadMatchCurveFromState()
    {
        std::array<float, points> c {};
        auto tokens = juce::StringArray::fromTokens (state.state.getProperty ("matchCurve").toString(), " ", "");
        if (tokens.size() == points)
            for (int i = 0; i < points; ++i) c[(size_t) i] = juce::jlimit (-6.0f, 6.0f, tokens[i].getFloatValue());
        shaper.setMatchCurve (c);
    }

    void learnInput (const juce::AudioBuffer<float>& b)
    {
        if (resetLoudness.exchange (false))
        {
            inputLoudness.reset();
            mixPeak = 0.0f; mixMid = 0.0; mixSide = 0.0;
        }
        inputLoudness.process (b);
        const int n = b.getNumSamples();
        float pk = mixPeak.load();
        double mE = 0, sE = 0;
        for (int i = 0; i < n; ++i)
        {
            const float l = b.getSample (0, i), r = b.getNumChannels() > 1 ? b.getSample (1, i) : l;
            pk = juce::jmax (pk, std::abs (l), std::abs (r));
            const double m = 0.5 * (l + r), s = 0.5 * (l - r);
            mE += m * m; sE += s * s;
        }
        mixPeak = pk;
        mixMid = mixMid.load() + mE;
        mixSide = mixSide.load() + sE;
    }

    Profile analyseFile (const juce::File& file)
    {
        Profile p;
        p.name = file.getFileNameWithoutExtension();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr) return p;
        const auto sr = reader->sampleRate;
        const int ch = juce::jlimit (1, 2, (int) reader->numChannels);
        const auto total = juce::jmin (reader->lengthInSamples, (juce::int64) (sr * 600.0));
        constexpr int order = 12, size = 1 << order, hop = size / 2;
        juce::dsp::FFT fft (order);
        std::vector<float> win ((size_t) size), frame ((size_t) size * 2);
        for (int i = 0; i < size; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size);
        std::array<double, points> power {};
        std::array<int, points> perPoint {};
        std::vector<int> binPoint ((size_t) size / 2);
        for (int k = 1; k < size / 2; ++k)
        {
            const auto hz = (float) (k * sr / size);
            binPoint[(size_t) k] = hz < 20.0f || hz > 20000.0f ? -1
                                 : juce::jlimit (0, points - 1, (int) std::round (std::log2 (hz / 20.0f) / std::log2 (1000.0f) * (points - 1)));
        }
        LoudnessMeter meter;
        meter.prepare (sr, ch);
        juce::AudioBuffer<float> buf (ch, size);
        double mE = 0, sE = 0;
        float peak = 0.0f;
        int frames = 0;
        const float norm = 4.0f / (float) size;
        for (juce::int64 pos = 0; pos + size <= total; pos += hop)
        {
            reader->read (&buf, 0, size, pos, true, ch > 1);
            // loudness / peak / width on the new hop only
            juce::AudioBuffer<float> fresh (buf.getArrayOfWritePointers(), ch, size - hop, hop);
            meter.process (fresh);
            for (int i = size - hop; i < size; ++i)
            {
                const float l = buf.getSample (0, i), r = ch > 1 ? buf.getSample (1, i) : l;
                peak = juce::jmax (peak, std::abs (l), std::abs (r));
                const double m = 0.5 * (l + r), s = 0.5 * (l - r);
                mE += m * m; sE += s * s;
            }
            std::array<double, points> framePow {};
            perPoint.fill (0);
            for (int c = 0; c < ch; ++c)
            {
                std::fill (frame.begin(), frame.end(), 0.0f);
                for (int i = 0; i < size; ++i) frame[(size_t) i] = buf.getSample (c, i) * win[(size_t) i];
                fft.performFrequencyOnlyForwardTransform (frame.data(), true);
                for (int k = 1; k < size / 2; ++k)
                    if (const auto pt = binPoint[(size_t) k]; pt >= 0)
                    {
                        const auto a = frame[(size_t) k] * norm;
                        framePow[(size_t) pt] += a * a / ch;
                        if (c == 0) ++perPoint[(size_t) pt];
                    }
            }
            double tot = 0;
            for (auto v : framePow) tot += v;
            if (tot < 1.0e-7) continue;   // skip silence, as the live learner does
            for (int i = 0; i < points; ++i)
                if (perPoint[(size_t) i] > 0) power[(size_t) i] += framePow[(size_t) i] / perPoint[(size_t) i];
            ++frames;
        }
        if (frames < 10) return p;
        // fill display points that no bin landed on (lowest octaves) from their neighbours
        for (int i = 0; i < points; ++i)
            p.spectrumDb[(size_t) i] = power[(size_t) i] > 0 ? (float) (10.0 * std::log10 (power[(size_t) i] / frames)) : -120.0f;
        for (int i = 1; i < points; ++i)
            if (p.spectrumDb[(size_t) i] <= -119.0f) p.spectrumDb[(size_t) i] = p.spectrumDb[(size_t) i - 1];
        for (int i = points - 2; i >= 0; --i)
            if (p.spectrumDb[(size_t) i] <= -119.0f) p.spectrumDb[(size_t) i] = p.spectrumDb[(size_t) i + 1];
        p.lufs = meter.getIntegrated();
        p.peakDb = juce::Decibels::gainToDecibels (peak, -100.0f);
        p.sideDb = juce::jmax (-40.0f, (float) (10.0 * std::log10 ((sE + 1.0e-12) / (mE + 1.0e-12))));   // -40 = mono
        p.valid = true;
        return p;
    }


    LoudnessMeter inputLoudness;
    std::atomic<float> mixPeak { 0.0f };
    std::atomic<double> mixMid { 0.0 }, mixSide { 0.0 };
    std::atomic<bool> resetLoudness { false };

    juce::AudioFormatManager formats;
    juce::ThreadPool pool { 1 };
    mutable juce::SpinLock refLock;
    Profile reference;
    juce::String refStatus;
};

/** The reference agent panel: load, learn, match, and a short report on a phosphor display. */
class AgentPanel : public juce::Component, private juce::Timer
{
public:
    explicit AgentPanel (ReferencePlugin& p) : proc (p)
    {
        for (auto* b : { &loadButton, &learnButton, &matchButton }) addAndMakeVisible (b);
        loadButton.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Reference track", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this] (const juce::FileChooser& fc)
                                  {
                                      if (fc.getResult().existsAsFile()) proc.loadReference (fc.getResult());
                                  });
        };
        learnButton.onClick = [this] { proc.resetLearning(); report = { "Learning the mix: play it from the start." }; repaint(); };
        matchButton.onClick = [this] { report = proc.applyReference(); repaint(); };
        startTimerHz (4);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto buttons = r.removeFromLeft (110);
        const auto h = buttons.getHeight() / 3;
        for (auto* b : { &loadButton, &learnButton, &matchButton })
            b->setBounds (buttons.removeFromTop (h).reduced (4, 3));
        screen = r.reduced (6, 2);
    }

    void paint (juce::Graphics& g) override
    {
        auto d = screen.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (d, 4.0f);
        g.setColour (colours::crtBlack);
        g.fillRoundedRectangle (d.reduced (2.0f), 3.0f);
        g.setColour (colours::phosphor);
        g.setFont (fonts::mono (11.0f));
        juce::StringArray lines;
        const auto ref = proc.getReference();
        const auto status = proc.getRefStatus();
        lines.add ("REF  " + (status.isNotEmpty() ? status : ref.valid ? ref.name + "  " + juce::String (ref.lufs, 1) + " LUFS" : juce::String ("none")));
        const auto mix = proc.getMixProfile();
        lines.add ("MIX  " + (mix.valid ? juce::String (mix.lufs, 1) + " LUFS learnt" : juce::String ("learning...")));
        lines.addArray (report);
        auto area = d.reduced (10.0f, 6.0f);
        for (auto& l : lines)
        {
            if (area.getHeight() < 12.0f) break;
            g.drawFittedText (l, area.removeFromTop (14.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
        }
    }

private:
    void timerCallback() override { repaint(); }

    ReferencePlugin& proc;
    HardButton loadButton { "LOAD REF" }, learnButton { "LEARN MIX" }, matchButton { "MATCH" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::StringArray report;
    juce::Rectangle<int> screen;
};

std::unique_ptr<juce::Component> ReferencePlugin::createExtraPanel (juce::String& name, int& weight)
{
    name = "Reference agent";
    weight = 8;
    return std::make_unique<AgentPanel> (*this);
}

#ifndef XAZA_NO_PLUGIN_ENTRY
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ReferencePlugin(); }
#endif
