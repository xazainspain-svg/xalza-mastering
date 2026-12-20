namespace xalza
{
namespace
{
    // knob order in the panel, grouped as REACTION / SHAPE / SCREEN (indices into VisualSettings)
    constexpr int knobOrder[] = { 0, 1, 3, 11,   2, 4, 5, 6, 7, 10, 9,   8, 12 };
    constexpr int groupSizes[] = { 4, 7, 2 };
    const char* groupNames[] = { "Reaction", "Shape", "Screen" };
    const char* shortNames[] = { "Sens", "Energy", "Complex", "Speed", "Depth", "Fluid", "Symm",
                                 "Rotate", "Persist", "Density", "Deform", "Intens", "Contrast" };
}

VisualDeck::VisualDeck (juce::ValueTree visualState) : tree (visualState)
{
    setWantsKeyboardFocus (true);
    addAndMakeVisible (engine);

    for (int m = 0; m < VisualEngine::numModes; ++m)
    {
        auto* b = modeButtons.add (new HardButton (VisualEngine::modeName (m), true));
        b->setRadioGroupId (7001);
        b->onClick = [this, m] { selectMode (m); };
        addChildComponent (b);
    }
    for (auto* t : { &artTab, &measureTab })
    {
        t->setRadioGroupId (7002);
        addAndMakeVisible (t);
    }
    artTab.onClick = [this] { showPage (true); };
    measureTab.onClick = [this] { showPage (false); };

    for (int i = 0; i < VisualSettings::numControls; ++i)
    {
        auto* k = knobs.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow));
        k->setRange (0.0, 100.0, 1.0);
        k->setTextValueSuffix (" %");
        k->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 52, 16);
        k->setDoubleClickReturnValue (true, 50.0);
        const auto idx = knobOrder[i];
        k->onValueChange = [this, k, idx]
        {
            engine.settings[idx] = (float) k->getValue() * 0.01f;
            tree.setProperty (VisualSettings::id (idx), k->getValue(), nullptr);
        };
        addAndMakeVisible (k);
    }

    randomButton.onClick = [this]
    {
        engine.randomize();
        for (int i = 0; i < VisualSettings::numControls; ++i)
            knobs[i]->setValue (std::round (engine.settings[knobOrder[i]] * 100.0f), juce::sendNotificationSync);
    };
    morphButton.onClick = [this]
    {
        engine.settings.autoMorph = morphButton.getToggleState();
        tree.setProperty ("autoMorph", engine.settings.autoMorph, nullptr);
    };
    fullButton.onClick = [this] { setFullScreen (fullButton.getToggleState()); };
    powerButton.onClick = [this]
    {
        engine.setActive (powerButton.getToggleState());
        tree.setProperty ("power", powerButton.getToggleState(), nullptr);
    };
    for (auto* b : { &randomButton, &morphButton, &fullButton, &powerButton })
        addAndMakeVisible (b);
    menuButton.onClick = [this] { setMenuOpen (menuButton.getToggleState()); };
    addAndMakeVisible (menuButton);

    loadFromState();
    startTimerHz (10);
}

VisualDeck::~VisualDeck()
{
    stopTimer();
}

void VisualDeck::loadFromState()
{
    const VisualSettings defaults;
    for (int i = 0; i < VisualSettings::numControls; ++i)
    {
        const auto idx = knobOrder[i];
        const auto def = (double) const_cast<VisualSettings&> (defaults)[idx] * 100.0;
        knobs[i]->setValue ((double) tree.getProperty (VisualSettings::id (idx), def), juce::sendNotificationSync);
    }
    engine.settings.autoMorph = (bool) tree.getProperty ("autoMorph", false);
    morphButton.setToggleState (engine.settings.autoMorph, juce::dontSendNotification);
    const auto power = (bool) tree.getProperty ("power", true);
    powerButton.setToggleState (power, juce::dontSendNotification);
    engine.setActive (power);
    const auto mode = (int) tree.getProperty ("mode", (int) VisualEngine::psychedelicFlow);
    selectMode (mode);
    showPage (VisualEngine::isArtistic (mode));
    setMenuOpen ((bool) tree.getProperty ("menuOpen", false));
}

void VisualDeck::setMenuOpen (bool shouldBeOpen)
{
    menuOpen = shouldBeOpen;
    menuButton.setToggleState (menuOpen, juce::dontSendNotification);
    tree.setProperty ("menuOpen", menuOpen, nullptr);
    updateVisibility();
    resized();
    repaint();
}

void VisualDeck::updateVisibility()
{
    for (auto* k : knobs)
        k->setVisible (! full && menuOpen);
    for (auto* b : { &randomButton, &morphButton, &powerButton })
        b->setVisible (! full && menuOpen);
    fullButton.setVisible (full || menuOpen);
    menuButton.setVisible (! full);
    artTab.setVisible (! full);
    measureTab.setVisible (! full);
    for (int m = 0; m < VisualEngine::numModes; ++m)
        modeButtons[m]->setVisible (! full && VisualEngine::isArtistic (m) == showingArt);
}

void VisualDeck::MenuButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const auto on = getToggleState();
    if (colours::flatFinish)
    {
        g.setColour (on ? colours::greenDim : (down ? colours::button.brighter (0.08f) : colours::button));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (on ? colours::green : (highlighted ? colours::textDark : colours::edge));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (colours::chassis.brighter (down ? 0.0f : 0.15f), r.getX(), r.getY(),
                                                 colours::chassis.darker (0.3f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
    }
    const auto bar = on ? colours::phosphor : highlighted ? colours::green : colours::green.withAlpha (0.6f);
    const auto icon = r.removeFromLeft (r.getHeight() + 6.0f);
    const auto w = icon.getHeight() * 0.55f, x = icon.getCentreX() - w * 0.5f;
    for (int i = -1; i <= 1; ++i)
    {
        const auto y = icon.getCentreY() + (float) i * icon.getHeight() * 0.22f;
        if (on) { g.setColour (bar.withAlpha (0.25f)); g.fillRoundedRectangle (x - 1.0f, y - 2.5f, w + 2.0f, 5.0f, 2.5f); }
        g.setColour (bar);
        g.fillRoundedRectangle (x, y - 1.25f, w, 2.5f, 1.25f);
    }
    g.setColour (bar);
    g.setFont (fonts::mono (11.0f));
    g.drawText (on ? "HIDE CONTROLS" : "VISUAL CONTROLS", r, juce::Justification::centredLeft);
}

void VisualDeck::selectMode (int m)
{
    engine.setMode (m);
    tree.setProperty ("mode", m, nullptr);
    modeButtons[m]->setToggleState (true, juce::dontSendNotification);
}

void VisualDeck::showPage (bool artistic)
{
    showingArt = artistic;
    (artistic ? artTab : measureTab).setToggleState (true, juce::dontSendNotification);
    updateVisibility();
    resized();
}

void VisualDeck::setFullScreen (bool shouldBeFull)
{
    full = shouldBeFull;
    fullButton.setToggleState (full, juce::dontSendNotification);
    updateVisibility();
    if (onFullScreenChanged)
        onFullScreenChanged (full);
    resized();
    repaint();
    if (full) grabKeyboardFocus();
}

bool VisualDeck::keyPressed (const juce::KeyPress& k)
{
    if (full && k == juce::KeyPress::escapeKey) { setFullScreen (false); return true; }
    return false;
}

void VisualDeck::timerCallback()
{
    // reflect AUTO MORPH changes on the mode buttons
    const auto m = engine.getMode();
    if (! modeButtons[m]->getToggleState())
    {
        modeButtons[m]->setToggleState (true, juce::dontSendNotification);
        tree.setProperty ("mode", m, nullptr);
    }
}

void VisualDeck::resized()
{
    auto r = getLocalBounds();
    if (full)
    {
        bezel = r;
        engine.setBounds (r.reduced (6));
        fullButton.setBounds (r.getRight() - 90, r.getBottom() - 40, 76, 28);
        return;
    }

    knobArea = menuOpen ? r.removeFromBottom (112) : juce::Rectangle<int>();
    listArea = r.removeFromLeft (168);
    bezel = r.reduced (8, 2);
    engine.setBounds (bezel.reduced (22, 20));

    // mode list
    auto list = listArea.reduced (6, 4);
    menuButton.setBounds (list.removeFromTop (26).reduced (2, 0));
    list.removeFromTop (6);
    auto tabs = list.removeFromTop (28);
    artTab.setBounds (tabs.removeFromLeft (tabs.getWidth() / 2).reduced (2, 0));
    measureTab.setBounds (tabs.reduced (2, 0));
    list.removeFromTop (8);
    const auto count = showingArt ? VisualEngine::firstMeasurementMode : VisualEngine::numModes - VisualEngine::firstMeasurementMode;
    const auto rowH = juce::jmin (30, list.getHeight() / juce::jmax (1, count));
    for (int m = 0; m < VisualEngine::numModes; ++m)
        if (VisualEngine::isArtistic (m) == showingArt)
            modeButtons[m]->setBounds (list.removeFromTop (rowH).reduced (0, 2));

    if (! menuOpen)
        return;

    // drawer: knobs in three engraved groups + buttons on the right
    auto k = knobArea.reduced (6, 4);
    auto buttons = k.removeFromRight (190);
    auto bRow1 = buttons.removeFromTop (buttons.getHeight() / 2).reduced (2, 8);
    auto bRow2 = buttons.reduced (2, 8);
    randomButton.setBounds (bRow1.removeFromLeft (bRow1.getWidth() / 2).reduced (2, 0));
    morphButton.setBounds (bRow1.reduced (2, 0));
    fullButton.setBounds (bRow2.removeFromLeft (bRow2.getWidth() / 2).reduced (2, 0));
    powerButton.setBounds (bRow2.reduced (2, 0));

    const auto knobW = k.getWidth() / (VisualSettings::numControls + 1);
    int idx = 0;
    for (int g = 0; g < 3; ++g)
    {
        auto grp = k.removeFromLeft (knobW * groupSizes[g] + (g < 2 ? knobW / 2 : 0));
        groups[(size_t) g] = grp;
        auto inner = grp.withTrimmedTop (16).withTrimmedRight (g < 2 ? knobW / 2 : 0);
        for (int i = 0; i < groupSizes[g]; ++i, ++idx)
            knobs[idx]->setBounds (inner.removeFromLeft (knobW).withTrimmedTop (14).reduced (2, 0));
    }
}

void VisualDeck::paint (juce::Graphics& g)
{
    if (full)
    {
        g.fillAll (colours::crtBlack);
        return;
    }

    // CRT bezel: thick matte frame with an inner lip, screws in the corners
    const auto b = bezel.toFloat();
    if (colours::flatFinish)
    {
        drawDisplayFrame (g, b, engine.getBounds().toFloat().expanded (2.0f), 3.0f);
    }
    else
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (b.translated (0.0f, 3.0f).expanded (2.0f), 14.0f);
        g.setGradientFill (juce::ColourGradient (colours::chassis.brighter (0.12f), b.getX(), b.getY(),
                                                 colours::chassis.darker (0.25f), b.getX(), b.getBottom(), false));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawRoundedRectangle (b.reduced (1.0f), 12.0f, 1.0f);
        const auto lip = engine.getBounds().toFloat().expanded (8.0f);
        g.setColour (colours::panel.darker (0.4f));
        g.fillRoundedRectangle (lip, 10.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (lip, 10.0f, 2.0f);
        for (auto p : { b.getTopLeft().translated (11, 11), b.getTopRight().translated (-11, 11),
                        b.getBottomLeft().translated (11, -11), b.getBottomRight().translated (-11, -11) })
            drawScrew (g, p, 4.5f);
    }

    drawInsetPanel (g, listArea.reduced (2).toFloat());
    if (! menuOpen)
        return;
    drawInsetPanel (g, knobArea.reduced (2).toFloat());
    for (int i = 0; i < 3; ++i)
        drawEngravedText (g, groupNames[i], groups[(size_t) i].withHeight (20).toFloat().translated (0, 4),
                          juce::Justification::centred, 11.0f, true);
    int idx = 0;
    for (int gi = 0; gi < 3; ++gi)
        for (int i = 0; i < groupSizes[gi]; ++i, ++idx)
            drawEngravedText (g, shortNames[knobOrder[idx]], knobs[idx]->getBounds().toFloat().withHeight (14).translated (0, -14),
                              juce::Justification::centred, 9.5f, true);
}
} // namespace xalza
