// XAZA MONITOR CALIBRATOR - JUCE audio processor (host wrapper around xaza::mcal::Engine).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "MonitorCalibratorEngine.h"
#include "XazaVisualTap.h"

class MonitorCalibratorProcessor : public juce::AudioProcessor
{
public:
    MonitorCalibratorProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Monitor Calibrator"; }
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

    juce::AudioProcessorValueTreeState state;
    xazaui::VisualTap visualTap;   // input and output for the live scene of the editor
    xaza::mcal::Meters& meters() { return engine.meters; }
    int latencySamples() const { return getLatencySamples(); }
    double sampleRateForUi() const { return getSampleRate() > 0.0 ? getSampleRate() : 48000.0; }

    /** Current parameter values (message thread, for the editor curve). */
    xaza::mcal::Params readParams() const;

    /** Loads a measurement (text "Hz dB" per line). Message thread. Returns the number of points read. */
    int loadMeasurementText (const juce::String& text, const juce::String& name);
    void clearMeasurement() { loadMeasurementText ({}, {}); }
    std::vector<xaza::mcal::Point> measurementCopy() const { const juce::SpinLock::ScopedLockType l (measLock); return measUi; }
    juce::String measurementName() const { const juce::SpinLock::ScopedLockType l (measLock); return measName; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    xaza::mcal::Engine engine;
    xaza::dsp::LinearSmoother bypassMix;
    juce::AudioParameterBool* bypassParam = nullptr;
    std::vector<float> dryScratch[2];
    xaza::dsp::DelayLine bypassDelay;
    mutable juce::SpinLock measLock;
    std::vector<xaza::mcal::Point> measUi, measForAudio;
    juce::String measName;
    std::atomic<bool> measChanged { false };
    int currentLatency = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MonitorCalibratorProcessor)
};
