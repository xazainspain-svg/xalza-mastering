namespace xalza
{
PluginBase::PluginBase (juce::AudioProcessorValueTreeState::ParameterLayout layout)
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "XAZA", std::move (layout))
{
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
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && out == layouts.getMainInputChannelSet();
}

void PluginBase::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto ch = getTotalNumOutputChannels();
    setLatencySamples (0);
    prepareDsp (sampleRate, samplesPerBlock, ch);
    outputMeter.prepare (sampleRate, samplesPerBlock, ch);
    outputLoudness.prepare (sampleRate, ch);
    inputTap.setSampleRate (sampleRate);
    outputTap.setSampleRate (sampleRate);
}

void PluginBase::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    const auto pk = buffer.getMagnitude (0, buffer.getNumSamples());
    inputPeak = juce::jmax (pk, inputPeak.load() * 0.8f);
    inputTap.push (buffer);

    processDsp (buffer);

    outputMeter.process (buffer);
    outputLoudness.process (buffer);
    outputTap.push (buffer);
}

void PluginBase::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void PluginBase::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml));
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
    : AudioProcessorEditor (p), processor (p), spec (p.editorSpec()), deck (p.visualState())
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
    p.addVisualHooks (src);
    deck.engine.setSources (src);
    deck.onFullScreenChanged = [this] (bool) { resized(); repaint(); };
    addAndMakeVisible (deck);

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

    setSize (1280, 680 + panelRows * 160);
    startTimerHz (30);
}

GenericEditor::~GenericEditor()
{
    setLookAndFeel (nullptr);
}

void GenericEditor::paint (juce::Graphics& g)
{
    if (deck.isFullScreen())
    {
        g.fillAll (colours::crtBlack);
        return;
    }
    drawChassis (g, getLocalBounds(), spec.product, spec.subtitle + "  /  Mastering Engine MX-2026");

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
    if (deck.isFullScreen())
    {
        for (auto* c : getChildren())
            c->setVisible (c == &deck);
        deck.setBounds (getLocalBounds());
        return;
    }
    for (auto* c : getChildren())
        c->setVisible (c != &grBar || spec.showGainReduction);

    auto area = getLocalBounds().reduced (28, 8).withTrimmedTop (48).withTrimmedBottom (14);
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
}

void GenericEditor::timerCallback()
{
    grHold = juce::jmin (processor.popGainReduction(), grHold * 0.85f);
    grBar.setValue (grHold);
    inBar.setValue (processor.getInputPeakDb());
    outBar.setValue (processor.outputMeter.getCurrentDb());
    if (! deck.isFullScreen())
        repaint (meterColumn);
}
} // namespace xalza
