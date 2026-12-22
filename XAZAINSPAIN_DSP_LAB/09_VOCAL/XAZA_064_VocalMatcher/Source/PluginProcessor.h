// XAZA VOCAL MATCHER - JUCE audio processor: captures guide (sidechain) and dub (main input) along the host timeline,
// computes the matching maps and plays the dub back with the guide's timing, pitch and level (xaza::vmt engine).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <xazadsp/XazaDSP.h>
#include "VocalMatcherEngine.h"
#include "XazaVisualTap.h"

class VocalMatcherProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    VocalMatcherProcessor();
    ~VocalMatcherProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Vocal Matcher"; }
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
    const xaza::vmt::Capture& capture() const { return engine.capture; }
    const xaza::vmt::AlignResult& result() const { return alignment; }
    void realign() { dirty = true; }
    void clearTake();
    bool isCapturing() const { return state.getRawParameterValue ("capture")->load() > 0.5f; }
    double playheadSeconds() const { return playhead.load(); }
    bool hostIsPlaying() const { return playing.load(); }
    bool guideHasSignal() const { return guideLevel.load() > 1.0e-5f; }
    int latencySamples() const { return getLatencySamples(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void timerCallback() override;
    xaza::vmt::AlignSettings settings() const;
    xaza::vmt::MatchEngine engine;
    xaza::vmt::AlignResult alignment;
    xaza::dsp::LinearSmoother bypassMix, outGain;
    juce::AudioParameterBool* bypassParam = nullptr;
    std::vector<float> dryScratch[2];
    xaza::dsp::DelayLine bypassDelay;
    int currentShift = -1;
    double preparedRate = 48000.0;
    std::atomic<double> playhead { 0.0 };
    std::atomic<bool> playing { false };
    std::atomic<float> guideLevel { 0.0f };
    bool dirty = false, wasCapturing = false;
    float lastSmooth = -1.0f, lastDetail = -1.0f; int lastShift = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalMatcherProcessor)
};
