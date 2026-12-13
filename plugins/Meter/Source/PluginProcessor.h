#pragma once
#include <JuceHeader.h>

class MeterProcessor : public juce::AudioProcessor
{
public:
    MeterProcessor();
    ~MeterProcessor() override;
    void updateTrackProperties (const TrackProperties&) override;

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

    /** Thread-safe: the reset happens at the start of the next audio block. */
    void requestReset() noexcept { resetRequested = true; }

    xalza::LoudnessMeter loudness;
    xalza::TruePeakMeter truePeak;
    xalza::AudioTap tap;
    juce::ValueTree visualState { "VISUAL" };

private:
    std::atomic<bool> resetRequested { false };

    xalza::AudioTap linkTap;                          // Claude Link analysis (off unless the link listens)
    xalza::DemoGate demoGate;                         // licensing: silent gaps only after the trial
    std::unique_ptr<xalza::ClaudeBridge> claudeLink;  // last member: stopped first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeterProcessor)
};
