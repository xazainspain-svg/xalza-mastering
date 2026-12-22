// XAZA MULTIBAND SATURATOR - JUCE audio processor (host wrapper around xaza::mbsat::Engine).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "MultibandSaturatorEngine.h"
#include "XazaVisualTap.h"

class MultibandSaturatorProcessor : public juce::AudioProcessor
{
public:
    MultibandSaturatorProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Multiband Saturator"; }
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

    static juce::String bandId (int band, const char* field) { return "b" + juce::String (band + 1) + "_" + field; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState state;
    xazaui::VisualTap visualTap;   // input and output for the live scene of the editor
    xaza::mbsat::Meters& meters() { return engine.meters; }
    xaza::mbsat::Params readParams() const;

private:
    xaza::mbsat::Engine engine;
    xaza::dsp::DelayLine bypassDelay;
    xaza::dsp::LinearSmoother bypassMix;
    juce::AudioParameterBool* bypassParam = nullptr;
    std::vector<float> dryScratch[2];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultibandSaturatorProcessor)
};
