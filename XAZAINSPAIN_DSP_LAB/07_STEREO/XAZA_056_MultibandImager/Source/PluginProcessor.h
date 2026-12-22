// XAZA MULTIBAND IMAGER - JUCE audio processor (host wrapper around xaza::mbi::Engine). Latency 0.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "MultibandImagerEngine.h"
#include "XazaVisualTap.h"

class MultibandImagerProcessor : public juce::AudioProcessor
{
public:
    MultibandImagerProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Multiband Imager"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Factory presets are applied from the editor; the host sees one program (state restore stays exact).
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

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    xaza::mbi::Params readParams() const;

    juce::AudioProcessorValueTreeState state;
    xazaui::VisualTap visualTap;   // input and output for the live scene of the editor
    xaza::mbi::Engine engine;

private:
    juce::AudioParameterBool* bypassParam = nullptr;
    xaza::dsp::LinearSmoother bypassMix;
    std::array<std::vector<float>, 2> dryScratch;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultibandImagerProcessor)
};
