// XAZA PROTOTYPE EQ - JUCE audio processor (host wrapper around xaza::pte::Engine).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PrototypeEqEngine.h"
#include "XazaVisualTap.h"

class PrototypeEqProcessor : public juce::AudioProcessor
{
public:
    PrototypeEqProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Prototype EQ"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Factory presets are applied from the editor (not host programs, so state restore stays exact).
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    struct FactoryPreset { const char* name; std::vector<std::pair<juce::String, float>> values; };
    static const std::vector<FactoryPreset>& factoryPresets();
    void applyFactoryPreset (int index);

    juce::AudioProcessorValueTreeState state;
    xazaui::VisualTap visualTap;   // input and output for the live scene of the editor
    xaza::pte::Meters& meters() { return engine.meters; }
    int latencySamples() const { return getLatencySamples(); }
    double sampleRateForUi() const { return getSampleRate() > 0.0 ? getSampleRate() : 48000.0; }

    /** Current parameter values (message thread, for the editor curve). */
    xaza::pte::Params readParams() const;

    static juce::StringArray typeNames() { return { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Band Pass", "Notch", "Tilt", "All Pass" }; }
    static juce::StringArray protoNames() { return { "Butterworth", "Bessel", "Chebyshev 0.5 dB", "Linkwitz-Riley" }; }
    static juce::StringArray routeNames() { return { "Stereo", "Left", "Right", "Mid", "Side" }; }
    static juce::String bandId (int band, const char* what) { return "b" + juce::String (band + 1) + what; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    xaza::pte::Engine engine;
    xaza::dsp::LinearSmoother bypassMix;
    juce::AudioParameterBool* bypassParam = nullptr;
    std::vector<float> dryScratch[2];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrototypeEqProcessor)
};
