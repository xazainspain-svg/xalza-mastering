#pragma once

namespace xalza
{
/** Band-selector panel for multi-band plugins: a row of band buttons (lit when the band is on)
    and the controls of the selected band. Controls are rebuilt on selection and bound to
    the band's parameters (bool -> button, choice -> selector, float -> knob). */
class BandPanel : public juce::Component, private juce::Timer
{
public:
    BandPanel (juce::AudioProcessorValueTreeState& s, int bands,
               std::function<juce::StringArray (int band)> paramsOf,
               std::function<juce::String (int band)> onParamOf)
        : state (s), numBands (bands), params (std::move (paramsOf)), onParam (std::move (onParamOf))
    {
        for (int b = 0; b < numBands; ++b)
        {
            auto* btn = bandButtons.add (new HardButton (juce::String (b + 1), false));
            btn->setRadioGroupId (0);
            btn->onClick = [this, b] { select (b); };
            addAndMakeVisible (btn);
        }
        select (0);
        startTimerHz (8);
    }

    void select (int band)
    {
        selected = band;
        controls.clear(); combos.clear(); buttons.clear();
        comboAtt.clear(); buttonAtt.clear(); captions.clear();
        for (auto& id : params (band))
        {
            auto* p = state.getParameter (id);
            if (p == nullptr) continue;
            juce::Component* c = nullptr;
            if (dynamic_cast<juce::AudioParameterChoice*> (p) != nullptr)
            {
                auto* box = combos.add (new juce::ComboBox());
                box->addItemList (p->getAllValueStrings(), 1);
                comboAtt.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (state, id, *box));
                c = box;
            }
            else if (dynamic_cast<juce::AudioParameterBool*> (p) != nullptr)
            {
                auto* b = buttons.add (new HardButton (p->getName (12), true));
                buttonAtt.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (state, id, *b));
                c = b;
            }
            else
            {
                c = new Knob (state, id, p->getName (16).upToFirstOccurrenceOf (" ", false, false));
                knobOwner.add (c);
            }
            captions.push_back ({ c, p->getName (16).upToFirstOccurrenceOf (" ", false, false) });
            controls.push_back (c);
            addAndMakeVisible (c);
        }
        // drop knobs of the previous band (kept until now so attachments detach cleanly)
        for (int i = knobOwner.size() - 1; i >= 0; --i)
            if (std::find (controls.begin(), controls.end(), knobOwner[i]) == controls.end())
                knobOwner.remove (i);
        refreshButtons();
        resized();
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (26);
        const auto bw = juce::jmin (44, top.getWidth() / juce::jmax (1, numBands));
        for (auto* b : bandButtons) b->setBounds (top.removeFromLeft (bw).reduced (2));
        r.removeFromTop (4);
        if (controls.empty()) return;
        const auto w = r.getWidth() / (int) controls.size();
        for (auto* c : controls)
        {
            auto cell = r.removeFromLeft (w);
            if (dynamic_cast<Knob*> (c) != nullptr) c->setBounds (cell.reduced (2, 0));
            else c->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth() - 6, 120), 26).translated (0, 6));
        }
    }

    void paint (juce::Graphics& g) override
    {
        for (auto& [c, text] : captions)
            if (dynamic_cast<Knob*> (c) == nullptr)
                drawEngravedText (g, text, c->getBounds().toFloat().withHeight (14).translated (0, -16),
                                  juce::Justification::centred, 10.0f, true);
    }

private:
    void timerCallback() override { refreshButtons(); }

    void refreshButtons()
    {
        for (int b = 0; b < numBands; ++b)
        {
            const auto on = state.getRawParameterValue (onParam (b))->load() > 0.5f;
            auto* btn = bandButtons[b];
            btn->setToggleState (on, juce::dontSendNotification);
            btn->setAlpha (b == selected ? 1.0f : 0.75f);
            btn->setButtonText (b == selected ? "[" + juce::String (b + 1) + "]" : juce::String (b + 1));
        }
    }

    juce::AudioProcessorValueTreeState& state;
    int numBands, selected = 0;
    std::function<juce::StringArray (int)> params;
    std::function<juce::String (int)> onParam;
    juce::OwnedArray<HardButton> bandButtons;
    // order matters: attachments before their components
    juce::OwnedArray<juce::Component> knobOwner;
    juce::OwnedArray<juce::ComboBox> combos;
    juce::OwnedArray<HardButton> buttons;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtt;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAtt;
    std::vector<juce::Component*> controls;
    std::vector<std::pair<juce::Component*, juce::String>> captions;
};
} // namespace xalza
