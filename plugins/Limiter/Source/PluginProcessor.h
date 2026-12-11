#pragma once
#include <JuceHeader.h>

class LimiterProcessor : public juce::AudioProcessor
{
public:
    LimiterProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }
    const juce::String getName() const override            { return JucePlugin_Name; }
    bool acceptsMidi() const override                      { return false; }
    bool producesMidi() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 0.0; }
    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;
    xalza::LookaheadLimiter limiter;
    xalza::TruePeakMeter outputMeter;
    xalza::LoudnessMeter outputLoudness;
    xalza::AudioTap inputTap, outputTap;      // UI visual engine (lock-free, no latency)
    juce::ValueTree visualState() { return state.state.getOrCreateChildWithName ("VISUAL", nullptr); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static constexpr double lookaheadMs = 1.5;
    static constexpr int oversamplingOrder = 2;   // 4x -> true-peak ceiling

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    xalza::SoftClipper clipper;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay;
    juce::AudioBuffer<float> dryBuffer;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inputGain { 1.0f };
    std::atomic<float>* inputParam = nullptr;
    std::atomic<float>* ceilingParam = nullptr;
    std::atomic<float>* releaseParam = nullptr;
    std::atomic<float>* clipParam = nullptr;
    std::atomic<float>* autoReleaseParam = nullptr;
    std::atomic<float>* linkParam = nullptr;
    std::atomic<float>* deltaParam = nullptr;
    std::atomic<float>* unityParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LimiterProcessor)
};
