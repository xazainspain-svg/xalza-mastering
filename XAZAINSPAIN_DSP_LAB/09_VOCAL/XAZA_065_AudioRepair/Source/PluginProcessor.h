// XAZA AUDIO REPAIR - JUCE audio processor: de-clip, de-click, de-hum and de-noise in one fixed-latency chain
// (xaza::rep engine). The learned noise profile is saved with the plug-in state.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <xazadsp/XazaDSP.h>
#include "AudioRepairEngine.h"
#include "XazaVisualTap.h"

class AudioRepairProcessor : public juce::AudioProcessor
{
public:
    AudioRepairProcessor();
    ~AudioRepairProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Audio Repair"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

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

    // ---- message thread ----
    const xaza::rep::RepairEngine& engineView() const { return engine; }
    void requestClearProfile() { clearRequest = true; }
    bool hasProfile() const { return engine.hasProfile(); }
    int clicksFixed() const { return engine.clicksFixed.load(); }
    int clipsFixed() const { return engine.clipsFixed.load(); }
    void resetCounters() { counterReset = true; }
    float inputPeakDb() const { return inPeak.load(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    xaza::rep::Settings settings() const;
    xaza::rep::RepairEngine engine;
    xaza::dsp::LinearSmoother bypassMix, outGain;
    juce::AudioParameterBool* bypassParam = nullptr;
    std::vector<float> dryScratch[2];
    xaza::dsp::DelayLine bypassDelay;
    double preparedRate = 48000.0;
    std::atomic<bool> clearRequest { false }, counterReset { false }, profilePending { false };
    std::atomic<float> inPeak { -120.0f };
    std::vector<double> pendingProfile[2];
    juce::SpinLock profileLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioRepairProcessor)
};
