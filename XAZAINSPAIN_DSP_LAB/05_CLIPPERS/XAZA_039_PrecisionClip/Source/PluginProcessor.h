// XAZA PRECISION CLIP - JUCE audio processor (host wrapper around xaza::clip::Engine).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PrecisionClipEngine.h"
#include "XazaVisualTap.h"

class PrecisionClipProcessor : public juce::AudioProcessor
{
public:
    PrecisionClipProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Precision Clip"; }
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

    struct FactoryPreset { const char* name; std::vector<std::pair<const char*, float>> values; };
    static const std::vector<FactoryPreset>& factoryPresets();
    void applyFactoryPreset (int index);

    /** Static transfer curve of the current parameter values, for the editor (message thread). */
    double transferCurve (double x) const;

    juce::AudioProcessorValueTreeState state;
    xazaui::VisualTap visualTap;   // input and output for the live scene of the editor
    xaza::clip::Meters& meters() { return engine.meters; }

    /** Clip-depth history for the editor (lock-free single producer / single consumer). */
    static constexpr int historySize = 256;
    std::array<std::atomic<float>, historySize> history {};
    std::atomic<int> historyWrite { 0 };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    xaza::clip::Params readParams() const;

    xaza::clip::Engine engine;
    xaza::dsp::DelayLine bypassDelay;
    xaza::dsp::LinearSmoother bypassMix;
    juce::AudioParameterBool* bypassParam = nullptr;
    std::vector<float> dryScratch[2];
    float historyAccum = 0.0f;
    int historyCount = 0, historyInterval = 1024;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrecisionClipProcessor)
};
