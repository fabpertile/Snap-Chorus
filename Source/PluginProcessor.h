#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"
#include <vector>

class SnapChorusProcessor : public juce::AudioProcessor
{
public:
    SnapChorusProcessor();
    ~SnapChorusProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Snap Chorus"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    sc::Engine engine;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    std::vector<float> scratch;   // stands in for the right channel when the track is mono

    std::atomic<float>* speed  = nullptr;
    std::atomic<float>* pitch  = nullptr;
    std::atomic<float>* depth  = nullptr;
    std::atomic<float>* lfoRate   = nullptr;
    std::atomic<float>* lfoAmount = nullptr;
    std::atomic<float>* lfoOnSpeed = nullptr;
    std::atomic<float>* lfoOnPitch = nullptr;
    std::atomic<float>* lfoOnDepth = nullptr;
    std::atomic<float>* bypass = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SnapChorusProcessor)
};
