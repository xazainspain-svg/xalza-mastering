namespace xalza
{
static juce::AudioProcessorValueTreeState::ParameterLayout withAutoGainParam (juce::AudioProcessorValueTreeState::ParameterLayout l, bool add, bool def = true)
{
    if (add)
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "autoGain", 1 }, "Auto gain", def));
    // host bypass: delay-compensated and crossfaded in processBlock (see HostBypass)
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return l;
}

juce::AudioProcessor::BusesProperties PluginBase::busesFor (bool sidechain)
{
    auto b = BusesProperties()
                 .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                 .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
    if (sidechain)
        b = b.withInput ("Sidechain", juce::AudioChannelSet::stereo(), false);
    return b;
}

PluginBase::PluginBase (juce::AudioProcessorValueTreeState::ParameterLayout layout, bool withAutoGain)
    : PluginBase (std::move (layout), Options { withAutoGain, true, false })
{
}

PluginBase::PluginBase (juce::AudioProcessorValueTreeState::ParameterLayout layout, Options options)
    : AudioProcessor (busesFor (options.sidechain)),
      state (*this, nullptr, "XAZA", withAutoGainParam (std::move (layout), options.autoGain, options.autoGainDefault)),
      withSidechainBus (options.sidechain),
      hasAutoGain (options.autoGain)
{
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            auto e = std::make_unique<ParamEntry>();
            e->id = r->paramID.toStdString();
            e->raw = state.getRawParameterValue (r->paramID);
            e->smooth = dynamic_cast<juce::AudioParameterFloat*> (r) != nullptr;
            e->range = r->getNormalisableRange().getRange().getLength();
            e->cur = e->prev = e->raw->load();
            params.push_back (std::move (e));
        }
    std::sort (params.begin(), params.end(), [] (const auto& a, const auto& b) { return a->id < b->id; });

    claudeLink = std::make_unique<ClaudeBridge> (ClaudeBridge::Host {
        this, &linkTap,
        [this]
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("lufs_momentary", outputLoudness.getMomentary());
            o->setProperty ("lufs_short_term", outputLoudness.getShortTerm());
            o->setProperty ("lufs_integrated", outputLoudness.getIntegrated());
            o->setProperty ("lra_lu", outputLoudness.getRange());
            o->setProperty ("true_peak_dbtp", outputMeter.getCurrentDb());
            o->setProperty ("true_peak_max_dbtp", outputMeter.getMaxDb());
            o->setProperty ("input_peak_dbfs", getInputPeakDb());
            o->setProperty ("gain_reduction_max_db", linkGrDb.exchange (0.0f));   // deepest since last read
            return juce::var (o);
        },
        [this] { linkMeterReset = true; },
        [this] { return linkActions(); },
        [this] (const juce::String& name, const juce::var& args) { return runLinkAction (name, args); } });
}

PluginBase::~PluginBase()
{
    claudeLink.reset();
}

void PluginBase::updateTrackProperties (const TrackProperties& properties)
{
    if (claudeLink != nullptr && properties.name.has_value())
        claudeLink->setTrackName (*properties.name);
}

const PluginBase::ParamEntry* PluginBase::find (const char* id) const noexcept
{
    size_t lo = 0, hi = params.size();
    while (lo < hi)
    {
        const auto mid = (lo + hi) / 2;
        const auto c = std::strcmp (params[mid]->id.c_str(), id);
        if (c == 0) return params[mid].get();
        if (c < 0) lo = mid + 1; else hi = mid;
    }
    return nullptr;
}

void PluginBase::advanceParams (int numSamples, bool snap) noexcept
{
    const auto a = snap ? 1.0f : 1.0f - std::exp (-(float) numSamples / (0.02f * (float) fs));
    for (auto& e : params)
    {
        const auto target = e->raw->load (std::memory_order_relaxed);
        const auto c = e->cur.load (std::memory_order_relaxed);
        e->prev.store (c, std::memory_order_relaxed);
        if (! e->smooth || snap) { e->cur.store (target, std::memory_order_relaxed); continue; }
        auto next = c + (target - c) * a;
        if (std::abs (target - next) < 1.0e-5f * e->range) next = target;
        e->cur.store (next, std::memory_order_relaxed);
    }
}

bool PluginBase::autoGainBypassed() const
{
    return (find ("delta") != nullptr && flag ("delta")) || (find ("listen") != nullptr && flag ("listen"));
}

std::unique_ptr<juce::AudioParameterFloat> PluginBase::floatParam (const juce::String& id, const juce::String& name,
                                                                   float min, float max, float def, const juce::String& unit,
                                                                   int decimals, float skewCentre)
{
    juce::NormalisableRange<float> range (min, max);
    if (skewCentre > min && skewCentre < max)
        range.setSkewForCentre (skewCentre);
    auto attrs = juce::AudioParameterFloatAttributes().withLabel (unit).withStringFromValueFunction (
        [unit, decimals] (float v, int)
        {
            if (unit == "Hz" && v >= 1000.0f) return juce::String (v / 1000.0f, 2) + " kHz";
            // values that round to zero read "0.0", never "-0.0"
            const auto scale = std::pow (10.0f, (float) decimals);
            if (std::abs (v) * scale < 0.5f) v = 0.0f;
            if (unit.startsWith (":")) return juce::String (v, decimals) + unit;   // ratios: "2.0:1"
            return juce::String (v, decimals) + (unit.isEmpty() ? "" : " " + unit);
        });
    return std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def, attrs);
}

std::unique_ptr<juce::AudioParameterChoice> PluginBase::choiceParam (const juce::String& id, const juce::String& name,
                                                                     const juce::StringArray& choices, int def)
{
    return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, choices, def);
}

std::unique_ptr<juce::AudioParameterBool> PluginBase::boolParam (const juce::String& id, const juce::String& name, bool def)
{
    return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def);
}

bool PluginBase::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! (sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo()))
            return false;
    }
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && out == layouts.getMainInputChannelSet();
}

void PluginBase::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto ch = getMainBusNumOutputChannels();
    fs = sampleRate;
    scActive = false;
    advanceParams (0, true);
    advanceParams (0, true);
    setLatencySamples (0);
    prepareDsp (sampleRate, juce::jmin (samplesPerBlock, subBlockSize), ch);
    // K-weighting (BS.1770 shelf + high-pass) for the loudness-matched auto gain
    for (auto* f : { &kShelfIn, &kShelfOut }) { f->reset(); f->setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highShelf, sampleRate, 1681.97, 0.7072, 4.0)); }
    for (auto* f : { &kHpIn, &kHpOut })       { f->reset(); f->setCoeffs (BiquadCoeffs::make (BiquadCoeffs::highPass, sampleRate, 38.13, 0.5003, 0.0)); }
    meanIn = meanOut = 0.0;
    inHistory.assign (2048, 0.0);
    inHistoryPos = subBlocksSeen = agLearned = gridPhase = 0;
    cellEnergyIn = cellEnergyOut = 0.0;
    agPrimed = false;
    agGain = agPrevGain = 1.0f;
    float db = 0.0f;
    if (hasAutoGain && flag ("autoGain") && staticAutoGainDb (db))
        agGain = agPrevGain = juce::Decibels::decibelsToGain (db);
    outputMeter.prepare (sampleRate, samplesPerBlock, ch);
    outputLoudness.prepare (sampleRate, ch);
    hostBypass.setBypassed (flag ("bypass"));
    hostBypass.prepare (sampleRate, samplesPerBlock, ch);
    inputTap.setSampleRate (sampleRate);
    outputTap.setSampleRate (sampleRate);
    linkTap.setSampleRate (sampleRate);
}

void PluginBase::processBlock (juce::AudioBuffer<float>& hostBuffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    // main bus only from here on; an external sidechain (input bus 1) is read through sidechain()
    auto buffer = getBusBuffer (hostBuffer, false, 0);
    for (auto ch = getMainBusNumInputChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
    juce::AudioBuffer<float> scBlock;
    if (withSidechainBus && getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
        scBlock = getBusBuffer (hostBuffer, true, 1);
    {   // transport: tempo and musical position for tempo-synced processing
        transportNow.hasPpq = false;
        transportNow.playing = false;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto bpm = pos->getBpm()) transportNow.bpm = juce::jlimit (20.0, 999.0, *bpm);
                transportNow.playing = pos->getIsPlaying();
                if (auto ppq = pos->getPpqPosition()) { transportNow.ppq = *ppq; transportNow.hasPpq = true; }
            }
    }
    if (linkMeterReset.exchange (false))
    {
        outputMeter.reset();
        outputLoudness.reset();
    }

    const auto pk = buffer.getMagnitude (0, buffer.getNumSamples());
    inputPeak = juce::jmax (pk, inputPeak.load() * 0.8f);
    inputTap.push (buffer);
    hostBypass.setBypassed (forceBypass || flag ("bypass"));
    hostBypass.pushInput (buffer);

    // sub-blocks on a fixed 32-sample grid in absolute time: control-rate work (parameter smoothing,
    // coefficient updates, auto gain) happens at the same samples whatever the host block size
    const auto n = buffer.getNumSamples(), chs = buffer.getNumChannels();
    for (int start = 0; start < n;)
    {
        const auto len = juce::jmin (subBlockSize - gridPhase, n - start);
        advanceParams (len, false);
        juce::AudioBuffer<float> sub (buffer.getArrayOfWritePointers(), chs, start, len);
        scActive = scBlock.getNumChannels() > 0;
        if (scActive)
            scSub.setDataToReferTo (scBlock.getArrayOfWritePointers(), scBlock.getNumChannels(), start, len);
        if (hasAutoGain) runAutoGain (sub, sub, true);
        processDsp (sub);
        if (transportNow.hasPpq)   // musical position of the next sub-block
            transportNow.ppq += (double) len * transportNow.bpm / (60.0 * fs);
        if (hasAutoGain) runAutoGain (sub, sub, false);
        start += len;
        gridPhase = (gridPhase + len) % subBlockSize;
    }
    hostBypass.apply (buffer, getLatencySamples());

    outputMeter.process (buffer);
    outputLoudness.process (buffer);
    outputTap.push (buffer);
    linkTap.push (buffer);   // no-op unless Claude Link is on
}

void PluginBase::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // only reached in hosts that ignore getBypassParameter(): same delay-compensated path
    forceBypass = true;
    processBlock (buffer, midi);
    forceBypass = false;
}

void PluginBase::runAutoGain (juce::AudioBuffer<float>& in, juce::AudioBuffer<float>& out, bool beforeDsp) noexcept
{
    // Works per 32-sample grid cell (see processBlock): energies of the pieces of a cell are summed,
    // the gain target is updated once per cell and ramped across it, so the result does not depend
    // on how the host splits its blocks.
    const auto n = in.getNumSamples();
    const auto chs = juce::jmin (in.getNumChannels(), Biquad::maxChannels);
    auto kEnergy = [&] (juce::AudioBuffer<float>& b, Biquad& shelf, Biquad& hp)
    {
        double e = 0.0;
        for (int c = 0; c < chs; ++c)
        {
            const auto* d = b.getReadPointer (c);
            for (int i = 0; i < n; ++i) { const auto k = hp.process (c, shelf.process (c, d[i])); e += (double) k * k; }
        }
        return e;
    };
    if (beforeDsp)
    {
        cellEnergyIn += kEnergy (in, kShelfIn, kHpIn);
        return;
    }

    const bool on = flag ("autoGain") && ! autoGainBypassed();
    const auto cellStart = gridPhase, cellEnd = gridPhase + n;   // this piece inside the cell
    if (cellStart == 0)
    {
        // new cell: target from everything measured up to the previous cell
        float target = 1.0f, db = 0.0f;
        if (on && staticAutoGainDb (db))
            target = juce::Decibels::decibelsToGain (juce::jlimit (-24.0f, 24.0f, db));
        else if (on && agPrimed && meanOut > 1.0e-12)
        {
            const auto want = juce::jlimit (0.0625f, 16.0f, (float) std::sqrt (meanIn / meanOut));   // +-24 dB
            // glide slowly so the compensation never pumps with the music
            const auto a = 1.0f - std::exp (-(float) subBlockSize / (0.3f * (float) fs));
            target = agGain * std::pow (want / agGain, a);
        }
        else if (on)
            target = agGain;
        agPrevGain = agGain;
        agGain = target;
        autoGainDbNow = juce::Decibels::gainToDecibels (agGain);
    }

    {   // output energy of the processed (pre auto gain) signal, user gains taken out
        float user = 0.0f;
        if (find ("output") != nullptr) user += param ("output");
        if (find ("makeup") != nullptr) user += param ("makeup");
        const auto userGain = juce::Decibels::decibelsToGain (user);
        cellEnergyOut += kEnergy (out, kShelfOut, kHpOut) / (double) (userGain * userGain);
    }

    // ramp prevGain -> gain across the cell; this piece takes its share
    const auto g0 = agPrevGain + (agGain - agPrevGain) * (float) cellStart / (float) subBlockSize;
    const auto g1 = agPrevGain + (agGain - agPrevGain) * (float) cellEnd / (float) subBlockSize;
    if (g0 == g1) { if (g0 != 1.0f) out.applyGain (g0); }
    else out.applyGainRamp (0, n, g0, g1);

    if (cellEnd < subBlockSize) return;

    // cell complete: per-sample mean energies, input read back latency-aligned
    inHistory[(size_t) inHistoryPos] = cellEnergyIn / (double) subBlockSize;
    inHistoryPos = (inHistoryPos + 1) % (int) inHistory.size();
    ++subBlocksSeen;
    const auto lagBlocks = juce::jlimit (0, (int) inHistory.size() - 1, (getLatencySamples() + subBlockSize / 2) / subBlockSize);
    energyIn = subBlocksSeen > lagBlocks + 1
                 ? inHistory[(size_t) ((inHistoryPos - 1 - lagBlocks + (int) inHistory.size()) % (int) inHistory.size())]
                 : 0.0;
    energyOut = cellEnergyOut / (double) subBlockSize;
    cellEnergyIn = cellEnergyOut = 0.0;
    if (on && energyIn > 1.0e-7)   // gate: only learn from material above ~-70 LUFS
    {
        // running mean until the 1.5 s window has filled, then an exponential window
        ++agLearned;
        const auto b = juce::jmax ((double) subBlockSize / (1.5 * fs), 1.0 / (double) agLearned);
        agPrimed = true;
        meanIn += (energyIn - meanIn) * b;
        meanOut += (energyOut - meanOut) * b;
    }
}

void PluginBase::loadFactoryPreset (int index)
{
    const auto& list = presetCache();
    if (index < 0 || index > (int) list.size()) return;
    currentPreset = index;
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (rp->getParameterID() != "autoGain" && rp->getParameterID() != "latency" && rp->getParameterID() != "bypass")
                rp->setValueNotifyingHost (rp->getDefaultValue());
    if (index == 0) return;
    for (auto& [id, value] : list[(size_t) index - 1].values)
        if (auto* rp = state.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

void PluginBase::getStateInformation (juce::MemoryBlock& dest)
{
    auto copy = state.copyState();
    copy.setProperty ("xazaPreset", currentPreset, nullptr);   // so a host restoring its program parameter does not re-apply it
    if (auto xml = copy.createXml())
        copyXmlToBinary (*xml, dest);
}

void PluginBase::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentPreset = tree.getProperty ("xazaPreset", 0);
            tree.removeProperty ("xazaPreset", nullptr);
            state.replaceState (tree);
            // re-announce every value: a parameter whose stored value equals its current one sends no
            // change, and the host's copy (e.g. an unsnapped bool) would otherwise stay stale
            for (auto* prm : getParameters())
                prm->sendValueChangedMessageToListeners (prm->getValue());
        }
}

juce::AudioProcessorEditor* PluginBase::createEditor()
{
    // first open: start on the plugin's own screen (the deck stores the mode from then on)
    auto vs = visualState();
    if (! vs.hasProperty ("mode"))
        vs.setProperty ("mode", editorSpec().defaultVisualMode, nullptr);
    return new GenericEditor (*this);
}

// ---- GenericEditor -----------------------------------------------------------------------------
GenericEditor::GenericEditor (PluginBase& p)
    : AudioProcessorEditor (p), processor (p), spec (p.editorSpecWithAutoGain()), deck (p.visualState())
{
    setLookAndFeel (&lnf);

    VisualSources src { &p.inputTap, &p.outputTap, [this]
    {
        MeterSnapshot m;
        m.lufsM = processor.outputLoudness.getMomentary();
        m.lufsS = processor.outputLoudness.getShortTerm();
        m.lufsI = processor.outputLoudness.getIntegrated();
        m.lra = processor.outputLoudness.getRange();
        m.truePeakDb = processor.outputMeter.getCurrentDb();
        m.truePeakMaxDb = processor.outputMeter.getMaxDb();
        m.gainReductionDb = grHold;
        m.hasGainReduction = spec.showGainReduction;
        return m;
    } };
    src.latencySamples = [&p] { return p.getLatencySamples(); };
    p.addVisualHooks (src);
    deck.engine.setSources (src);
    deck.onFullScreenChanged = [this] (bool) { resized(); repaint(); };
    addAndMakeVisible (deck);

    // factory presets
    presetBox.setTextWhenNothingSelected ("Presets");
    for (int i = 0; i < p.getNumFactoryPresets(); ++i) presetBox.addItem (p.getFactoryPresetName (i), i + 1);
    presetBox.setSelectedId (p.getCurrentFactoryPreset() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { processor.loadFactoryPreset (presetBox.getSelectedId() - 1); };
    presetBox.setTooltip ("Factory presets");
    addAndMakeVisible (presetBox);
    gpuButton.setToggleState (GpuRenderer::isEnabled(), juce::dontSendNotification);
    gpuButton.setTooltip ("GPU rendering (OpenGL). Shared by all XAZA plugins.");
    gpuButton.onClick = [this]
    {
        const bool on = gpuButton.getToggleState();
        GpuRenderer::setEnabled (on);
        if (on) gpu.attach (*this); else gpu.detach();
    };
    addAndMakeVisible (gpuButton);

    int totalItems = 0;
    for (auto& g : spec.groups)
    {
        Panel panel { g.name, {}, {} };
        for (auto& id : g.params)
        {
            auto* param = p.state.getParameter (id);
            jassert (param != nullptr);
            if (param == nullptr) continue;
            juce::Component* c = nullptr;
            if (dynamic_cast<juce::AudioParameterChoice*> (param) != nullptr)
            {
                auto* box = combos.add (new juce::ComboBox());
                box->addItemList (param->getAllValueStrings(), 1);
                comboAttachments.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (p.state, id, *box));
                c = box;
            }
            else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
            {
                auto* b = buttons.add (new HardButton (param->getName (24), true));
                buttonAttachments.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (p.state, id, *b));
                c = b;
            }
            else
            {
                c = knobs.add (new Knob (p.state, id, param->getName (16)));
            }
            captions[c] = param->getName (16);
            addAndMakeVisible (c);
            panel.items.push_back (c);
            ++totalItems;
        }
        panels.push_back (panel);
    }
    {
        juce::String name;
        int weight = 4;
        extraPanel = p.createExtraPanel (name, weight);
        if (extraPanel != nullptr)
        {
            addAndMakeVisible (*extraPanel);
            panels.push_back ({ name, {}, { extraPanel.get() }, weight, true });
            totalItems += weight;
        }
    }
    for (auto& panel : panels)
        if (panel.weight == 0) panel.weight = juce::jmax (1, (int) panel.items.size());
    panelRows = totalItems > 22 ? 3 : totalItems > 11 ? 2 : 1;

    addAndMakeVisible (inBar);
    addAndMakeVisible (outBar);
    if (spec.showGainReduction)
        addAndMakeVisible (grBar);

    scaler.init (*this, 1280, 680 + panelRows * 160, p.visualState());
    gpu.attachIfEnabled (*this);
    startTimerHz (30);
}

GenericEditor::~GenericEditor()
{
    gpu.detach();
    setLookAndFeel (nullptr);
}

void GenericEditor::paint (juce::Graphics& g)
{
    if (deck.isFullScreen())
    {
        g.fillAll (colours::crtBlack);
        return;
    }
    scaler.apply (g);   // drawn at design size, scaled with the window
    // technical model name (EQ8, C1, ...) from the product name, the descriptive name as subtitle
    auto model = getAudioProcessor()->getName().fromFirstOccurrenceOf ("XAZA ", false, false);
    if (model.isEmpty()) model = spec.product;
    drawChassis (g, scaler.bounds(), model, spec.subtitle + "  /  " + spec.engine);

    drawInsetPanel (g, meterColumn.toFloat());
    auto col = meterColumn.reduced (10);
    drawEngravedText (g, "Levels", col.removeFromTop (20).toFloat(), juce::Justification::centred, 12.0f, true);
    auto labels = col.removeFromTop (16);
    const auto n = spec.showGainReduction ? 3 : 2;
    const auto w = labels.getWidth() / n;
    drawEngravedText (g, "In", labels.removeFromLeft (w).toFloat(), juce::Justification::centred, 10.0f, true);
    drawEngravedText (g, "Out", labels.removeFromLeft (w).toFloat(), juce::Justification::centred, 10.0f, true);
    if (spec.showGainReduction)
        drawEngravedText (g, "GR", labels.toFloat(), juce::Justification::centred, 10.0f, true);

    auto readouts = meterColumn.reduced (10).removeFromBottom (210);
    auto box = [&] (const juce::String& caption, const juce::String& value)
    {
        auto r = readouts.removeFromTop (70);
        drawEngravedText (g, caption, r.removeFromTop (18).toFloat(), juce::Justification::centredLeft, 10.0f, true);
        auto d = r.reduced (0, 4).toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (d, 4.0f);
        g.setColour (colours::crtBlack);
        g.fillRoundedRectangle (d.reduced (2.0f), 3.0f);
        g.setColour (colours::phosphor);
        g.setFont (fonts::mono (22.0f));
        g.drawText (value, d.reduced (10.0f, 0.0f), juce::Justification::centredRight);
    };
    auto fmt = [] (float v, const char* unit) { return v <= -99.0f ? juce::String ("--") : juce::String (v, 1) + unit; };
    box ("LUFS (I)", fmt (processor.outputLoudness.getIntegrated(), ""));
    box ("True peak max", fmt (processor.outputMeter.getMaxDb(), " dBTP"));
    box ("Range", juce::String (processor.outputLoudness.getRange(), 1) + " LU");

    for (auto& p : panels)
    {
        drawInsetPanel (g, p.bounds.toFloat());
        drawEngravedText (g, p.name, p.bounds.toFloat().withHeight (22).translated (12, 3),
                          juce::Justification::centredLeft, 11.0f, true);
        for (auto* c : p.items)
            if (! p.custom && dynamic_cast<Knob*> (c) == nullptr)   // knobs engrave their own caption
                drawEngravedText (g, captions[c], c->getBounds().toFloat().withHeight (16).translated (0, -18),
                                  juce::Justification::centred, 10.0f, true);
    }
}

void GenericEditor::resized()
{
    const auto full = scaler.begin (*this);
    if (deck.isFullScreen())
    {
        for (auto* c : getChildren())
            c->setVisible (c == &deck || EditorScaler::isResizer (c));
        deck.setBounds (full);
        scaler.end (*this);
        return;
    }
    for (auto* c : getChildren())
        c->setVisible (c != &grBar || spec.showGainReduction);

    presetBox.setBounds (28 + 70 + 100, 12, 240, 24);
    gpuButton.setBounds (presetBox.getRight() + 8, 12, 48, 24);
    auto area = full.reduced (28, 8).withTrimmedTop (48).withTrimmedBottom (14);
    auto panelArea = area.removeFromBottom (panelRows * 160 + (panelRows - 1) * 8);
    area.removeFromBottom (8);
    meterColumn = area.removeFromRight (230);
    area.removeFromRight (8);
    deck.setBounds (area);

    auto col = meterColumn.reduced (10).withTrimmedTop (40).withTrimmedBottom (220);
    const auto n = spec.showGainReduction ? 3 : 2;
    const auto bw = col.getWidth() / n;
    inBar.setBounds (col.removeFromLeft (bw).reduced (14, 0));
    outBar.setBounds (col.removeFromLeft (bw).reduced (14, 0));
    grBar.setBounds (col.reduced (14, 0));

    // panels: split into rows with roughly equal item counts, widths proportional to item count
    std::vector<std::vector<Panel*>> rows ((size_t) panelRows);
    int total = 0;
    for (auto& p : panels) total += p.weight;
    int acc = 0;
    for (auto& p : panels)
    {
        const auto row = juce::jmin (panelRows - 1, acc * panelRows / juce::jmax (1, total));
        rows[(size_t) row].push_back (&p);
        acc += p.weight;
    }
    for (int r = 0; r < panelRows; ++r)
    {
        auto rowArea = panelArea.removeFromTop (160);
        panelArea.removeFromTop (8);
        int items = 0;
        for (auto* p : rows[(size_t) r]) items += p->weight;
        const auto gap = 8;
        const auto unit = (rowArea.getWidth() - gap * ((int) rows[(size_t) r].size() - 1)) / juce::jmax (1, items);
        for (size_t i = 0; i < rows[(size_t) r].size(); ++i)
        {
            auto* p = rows[(size_t) r][i];
            const auto wPanel = i + 1 == rows[(size_t) r].size() ? rowArea.getWidth() : unit * p->weight;
            p->bounds = rowArea.removeFromLeft (wPanel);
            rowArea.removeFromLeft (gap);
            auto inner = p->bounds.reduced (8, 8).withTrimmedTop (18);
            if (p->custom)
            {
                p->items[0]->setBounds (inner);
                continue;
            }
            const auto iw = inner.getWidth() / juce::jmax (1, (int) p->items.size());
            for (auto* c : p->items)
            {
                auto cell = inner.removeFromLeft (iw);
                if (dynamic_cast<Knob*> (c) != nullptr)
                    c->setBounds (cell.reduced (4, 0));
                else
                    c->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth() - 8, 130), 30).translated (0, 8));
            }
        }
    }
    scaler.end (*this);
}

void GenericEditor::timerCallback()
{
    grHold = juce::jmin (processor.popGainReduction(), grHold * 0.85f);
    grBar.setValue (grHold);
    inBar.setValue (processor.getInputPeakDb());
    outBar.setValue (processor.outputMeter.getCurrentDb());
    if (! deck.isFullScreen())
        repaint (scaler.toWindow (meterColumn));
}
} // namespace xalza
