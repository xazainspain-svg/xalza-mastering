// XAZA RESONANCE SUPPRESSOR - JUCE audio processor (host wrapper around xaza::reso::Engine).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "ResonanceSuppressorEngine.h"
#include "XazaVisualTap.h"

class ResonanceSuppressorProcessor : public juce::AudioProcessor
{
public:
    ResonanceSuppressorProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Resonance Suppressor"; }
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

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState state;
    xazaui::VisualTap visualTap;   // input and output for the live scene of the editor
    xaza::reso::Params readParams() const;

    xaza::reso::Engine engine;

private:
    xaza::dsp::DelayLine bypassDelay;
    xaza::dsp::LinearSmoother bypassMix;
    juce::AudioParameterBool* bypassParam = nullptr;
    std::vector<float> dryScratch[2];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonanceSuppressorProcessor)
};
