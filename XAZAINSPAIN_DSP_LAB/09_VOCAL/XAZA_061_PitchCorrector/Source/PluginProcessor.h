// XAZA PITCH CORRECTOR - JUCE audio processor (host wrapper around xaza::ptc::TuneEngine).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <xazadsp/XazaDSP.h>
#include "PitchCorrectorEngine.h"

class PitchCorrectorProcessor : public juce::AudioProcessor
{
public:
    PitchCorrectorProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Pitch Corrector"; }
    bool acceptsMidi() const override { return true; }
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
    int latencySamples() const { return getLatencySamples(); }

    /** Display frames produced by the audio thread (single consumer: the editor). */
    template <typename Fn> void popFrames (Fn&& fn)
    {
        auto& f = engine.fifo;
        int s1, n1, s2, n2;
        f.prepareToRead (xaza::ptc::TuneEngine::fifoSize, s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) fn (engine.fifoData[(size_t) (s1 + i)]);
        for (int i = 0; i < n2; ++i) fn (engine.fifoData[(size_t) (s2 + i)]);
        f.finishedRead (n1 + n2);
    }
    /** Key heard in the singing (key -1 while there is not enough). */
    xaza::ptc::KeyDetector::Result detectedKey() const { return engine.keyDetector.get(); }
    /** Absolute scale mask in use (bit 0 = C). */
    uint16_t currentMask() const;
    float a4() const { return state.getRawParameterValue ("a4")->load(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray& noteNames();

private:
    void readSettings();
    xaza::ptc::TuneEngine engine;
    xaza::dsp::LinearSmoother bypassMix, mixSmooth, outGain;
    juce::AudioParameterBool* bypassParam = nullptr;
    std::array<std::atomic<float>*, 12> noteParams {};
    std::array<std::array<std::atomic<float>*, 3>, xaza::ptc::maxHarmonies> harmonyParams {};
    std::vector<float> dryScratch[2];
    xaza::dsp::DelayLine bypassDelay;
    int currentLatency = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PitchCorrectorProcessor)
};
