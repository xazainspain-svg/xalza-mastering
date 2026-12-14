#pragma once
#include <JuceHeader.h>

class LimiterProcessor : public juce::AudioProcessor
{
public:
    LimiterProcessor();
    ~LimiterProcessor() override;
    void updateTrackProperties (const TrackProperties&) override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter ("bypass"); }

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
    xalza::LookaheadLimiter limiters[2];   // [0] standard, [1] low latency
    xalza::LookaheadLimiter& activeLimiter() noexcept { return limiters[low ? 1 : 0]; }
    xalza::TruePeakMeter outputMeter;
    xalza::LoudnessMeter outputLoudness;
    xalza::AudioTap inputTap, outputTap;      // UI visual engine (lock-free, no latency)
    juce::ValueTree visualState() { return state.state.getOrCreateChildWithName ("VISUAL", nullptr); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static constexpr double lookaheadMs = 1.5;
    // clipper runs 8x oversampled (linear phase, integer latency); the limiter detects true peaks at the base rate
    xalza::LinearOversampler oversamplers[2];
    bool low = false;
    void applyLatencyMode (bool newLow);
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> clipBypassDelay;
    juce::AudioBuffer<float> clipBypass;
    juce::SmoothedValue<float> clipBlend { 0.0f }, clipThreshold { 1.0f };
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
    std::atomic<float>* latencyParam = nullptr;
    std::atomic<float>* bypassParam = nullptr;
    xalza::HostBypass hostBypass;
    bool forceBypass = false;

    xalza::AudioTap linkTap;                          // Claude Link analysis (off unless the link listens)
    std::unique_ptr<xalza::ClaudeBridge> claudeLink;  // last member: stopped first
    std::atomic<bool> linkMeterReset { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LimiterProcessor)
};
