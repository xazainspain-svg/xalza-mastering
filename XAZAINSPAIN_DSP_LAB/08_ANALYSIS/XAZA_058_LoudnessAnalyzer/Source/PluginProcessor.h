// XAZA LOUDNESS ANALYZER - JUCE audio processor (pass-through, host wrapper around xaza::lufs::Engine).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "LoudnessAnalyzerEngine.h"
#include "XazaVisualTap.h"

class LoudnessAnalyzerProcessor : public juce::AudioProcessor
{
public:
    LoudnessAnalyzerProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Loudness Analyzer"; }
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

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState state;
    xazaui::VisualTap visualTap;   // input and output for the live scene of the editor
    xaza::lufs::Engine engine;

    /** Current delivery target (custom values come from the parameters). */
    xaza::lufs::Target currentTarget() const;

private:
    juce::AudioParameterBool* bypassParam = nullptr;
    bool wasPlaying = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoudnessAnalyzerProcessor)
};
