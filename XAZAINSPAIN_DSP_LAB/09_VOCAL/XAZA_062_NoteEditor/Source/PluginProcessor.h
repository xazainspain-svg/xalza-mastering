// XAZA NOTE EDITOR - JUCE audio processor: captures the sung take along the host timeline, splits it into notes
// and plays it back with the user's note edits (xaza::ned engine in graph mode).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <xazadsp/XazaDSP.h>
#include "NoteModel.h"
#include "XazaVisualTap.h"

class NoteEditorProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    NoteEditorProcessor();
    ~NoteEditorProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "XAZA Note Editor"; }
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
    int latencySamples() const { return getLatencySamples(); }

    // ---- note model (message thread) ----
    const xaza::ned::GraphTrack& track() const { return engine.graph; }
    std::vector<xaza::ned::Note> notes;           // edited by the editor, then markDirty()
    void markDirty() { dirty = true; }
    xaza::ned::Macros macros() const;
    void redetect();                               // new segmentation, edits carried over
    void clearTake();
    bool isRecording() const { return state.getRawParameterValue ("record")->load() > 0.5f; }
    double playheadSeconds() const { return playhead.load(); }
    bool hostIsPlaying() const { return playing.load(); }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void timerCallback() override;
    xaza::ned::TuneEngine engine;
    xaza::dsp::LinearSmoother bypassMix, mixSmooth, outGain;
    juce::AudioParameterBool* bypassParam = nullptr;
    std::vector<float> dryScratch[2];
    xaza::dsp::DelayLine bypassDelay;
    int currentLatency = 0;
    std::atomic<double> playhead { 0.0 };
    std::atomic<bool> playing { false };
    bool dirty = true, wasRecording = false;
    xaza::ned::Macros lastMacros { -1.0f, -1.0f };
    int ticksSinceSegment = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteEditorProcessor)
};
