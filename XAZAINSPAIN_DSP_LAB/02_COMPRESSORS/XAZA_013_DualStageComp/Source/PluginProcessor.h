// XAZA DUAL STAGE COMP - JUCE audio processor (host wrapper around xaza::dst::Engine).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DualStageCompEngine.h"
#include "XazaVisualTap.h"

class DualStageCompProcessor : public juce::AudioProcessor
{
public:
    DualStageCompProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Dual Stage Comp"; }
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

    juce::AudioProcessorValueTreeState state;
    xazaui::VisualTap visualTap;   // input and output for the live scene of the editor
    xaza::dst::Meters& meters() { return engine.meters; }
    int latencySamples() const { return getLatencySamples(); }

    /** Static curve of the current parameter values (message thread, for the editor). */
    double staticCurveDb (double levelDb) const;

    /** History for the editor, ~60 points per second (lock-free single producer / single consumer). */
    static constexpr int historySize = 300;
    struct HistoryPoint { std::atomic<float> inDb { -120.0f }, outDb { -120.0f }, grDb { 0.0f }; };
    std::array<HistoryPoint, historySize> history;
    std::atomic<int> historyWrite { 0 };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    xaza::dst::Params readParams() const;

    xaza::dst::Engine engine;
    xaza::dsp::LinearSmoother bypassMix;
    xaza::dsp::DelayLine bypassDelay;
    juce::AudioParameterBool* bypassParam = nullptr;
    std::vector<float> dryScratch[2];
    float accIn = -120.0f, accOut = -120.0f, accGr = 0.0f;
    int historyCount = 0, historyInterval = 800;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DualStageCompProcessor)
};
