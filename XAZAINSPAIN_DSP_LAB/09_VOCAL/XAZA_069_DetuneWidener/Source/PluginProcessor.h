// XAZA DETUNE WIDENER - JUCE audio processor (xaza::dtw engine). Latency 0; the dry path is untouched.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <xazadsp/XazaDSP.h>
#include "DetuneWidenerEngine.h"
#include "XazaVisualTap.h"

class DetuneWidenerProcessor : public juce::AudioProcessor
{
public:
    DetuneWidenerProcessor();
    ~DetuneWidenerProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Detune Widener"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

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
    xaza::dtw::Settings settings() const;
    double rate() const { return preparedRate; }
    float wetLevelDb() const { return wetLevel.load(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    xaza::dtw::WidenerEngine engine;
    std::vector<float> monoScratch;
    xaza::dsp::LinearSmoother bypassMix, outGain;
    juce::AudioParameterBool* bypassParam = nullptr;
    std::vector<float> dryScratch[2];
    double preparedRate = 48000.0;
    std::atomic<float> wetLevel { -120.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DetuneWidenerProcessor)
};
