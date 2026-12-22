// XAZA PRECISION EQ - JUCE audio processor (host wrapper around xaza::eq::Engine).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PrecisionEqEngine.h"
#include "XazaVisualTap.h"

class PrecisionEqProcessor : public juce::AudioProcessor
{
public:
    PrecisionEqProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Precision EQ"; }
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

    static juce::String pid (int band, const char* name) { return "b" + juce::String (band + 1) + "_" + name; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    /** Current parameter values (message or audio thread). */
    xaza::eq::Params readParams() const;
    double currentSampleRate() const { return sampleRateForDisplay.load(); }

    juce::AudioProcessorValueTreeState state;
    xazaui::VisualTap visualTap;   // input and output for the live scene of the editor
    xaza::eq::Meters& meters() { return engine.meters; }
    const xaza::eq::ResonanceSuppressor& resonance() const noexcept { return engine.reso; }

    /** Post-EQ mono signal for the analyser (single producer / single consumer). */
    static constexpr int fifoSize = 1 << 15;
    juce::AbstractFifo analyserFifo { fifoSize };
    std::vector<float> analyserBuffer = std::vector<float> ((size_t) fifoSize, 0.0f);

private:
    xaza::eq::Engine engine;
    xaza::dsp::LinearSmoother bypassMix, mixSmooth, deltaSmooth;
    juce::AudioParameterBool* bypassParam = nullptr;
    std::vector<float> dryScratch[2];
    static constexpr int dryDelaySize = 8192;   // > largest STFT (4096)
    std::array<std::vector<float>, 2> dryDelay { std::vector<float> (dryDelaySize, 0.0f), std::vector<float> (dryDelaySize, 0.0f) };
    int dryPos = 0, reportedLatency = 0;
    std::atomic<bool> isProcessing { false };
    std::atomic<double> sampleRateForDisplay { 48000.0 };
    std::array<std::array<std::atomic<float>*, 18>, xaza::eq::numBands> bandParams {};
    std::atomic<float>* outputParam = nullptr;
    std::atomic<float>* autoGainParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrecisionEqProcessor)
};
