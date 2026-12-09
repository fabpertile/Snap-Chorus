#include "PluginProcessor.h"
#include "PluginEditor.h"

using juce::String;

juce::AudioProcessorValueTreeState::ParameterLayout SnapChorusProcessor::createLayout()
{
    using FP = juce::AudioParameterFloat;
    using BP = juce::AudioParameterBool;
    using PID = juce::ParameterID;
    using Attr = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // SPEED: snaps per second between the slow and the fast playback speed
    layout.add (std::make_unique<FP> (PID { "speed", 1 }, "Speed",
                                      juce::NormalisableRange<float> (sc::kMinSpeedHz, sc::kMaxSpeedHz, 0.01f, 0.45f), 2.0f,
                                      Attr().withLabel ("Hz")
                                            .withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " Hz"; })
                                            .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue(); })));

    // PITCH: how far the copy's speed snaps either side of normal, 0 .. 30 %
    layout.add (std::make_unique<FP> (PID { "pitch", 1 }, "Pitch",
                                      juce::NormalisableRange<float> (0.f, sc::kMaxPitch, 0.0005f), sc::kDefaultPitch,
                                      Attr().withLabel ("%")
                                            .withStringFromValueFunction ([] (float v, int) { return String (v * 100.f, 1) + " %"; })
                                            .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 100.f; })));

    // DEPTH: how much of the snapping copy is added to the original
    layout.add (std::make_unique<FP> (PID { "depth", 1 }, "Depth",
                                      juce::NormalisableRange<float> (0.f, 1.f, 0.001f), 0.5f,
                                      Attr().withLabel ("%")
                                            .withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100.f)) + " %"; })
                                            .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 100.f; })));

    layout.add (std::make_unique<BP> (PID { "bypass", 1 }, "Bypass", false));
    return layout;
}

SnapChorusProcessor::SnapChorusProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    speed  = apvts.getRawParameterValue ("speed");
    pitch  = apvts.getRawParameterValue ("pitch");
    depth  = apvts.getRawParameterValue ("depth");
    bypass = apvts.getRawParameterValue ("bypass");
}

bool SnapChorusProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void SnapChorusProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

void SnapChorusProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2) return;

    sc::Params p;
    p.speedHz = speed->load();
    p.pitch   = pitch->load();
    p.depth   = depth->load();
    p.bypass  = bypass->load() > 0.5f;
    engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), buffer.getNumSamples(), p);
}

juce::AudioProcessorEditor* SnapChorusProcessor::createEditor() { return new SnapChorusEditor (*this); }

void SnapChorusProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, destData);
}

void SnapChorusProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SnapChorusProcessor(); }
