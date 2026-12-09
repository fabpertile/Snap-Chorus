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

// Mono in / mono out, stereo in / stereo out, and mono in / stereo out (the two copies snap in opposite halves,
// which spreads a mono source across the stereo field). Stereo in / mono out is not offered.
bool SnapChorusProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    if (in == mono)   return out == mono || out == stereo;
    if (in == stereo) return out == stereo;
    return false;
}

void SnapChorusProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    scratch.assign ((size_t) juce::jmax (samplesPerBlock, 512), 0.f);
    engine.prepare (sampleRate);
}

void SnapChorusProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getMainBusNumInputChannels(), numOut = getMainBusNumOutputChannels();
    if (numIn < 1 || buffer.getNumChannels() < 1) return;

    sc::Params p;
    p.speedHz = speed->load();
    p.pitch   = pitch->load();
    p.depth   = depth->load();
    p.bypass  = bypass->load() > 0.5f;

    if (numOut >= 2 && buffer.getNumChannels() >= 2)
    {
        if (numIn == 1)   // mono source feeding a stereo track: both sides start from the same signal
            buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
        engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), buffer.getNumSamples(), p);
        return;
    }

    // Mono in and out: the engine always runs two sides, so the second one works on a scratch copy and is dropped.
    // Only the left copy (slow first, then fast) is heard. Done in chunks so nothing is allocated here.
    float* mono = buffer.getWritePointer (0);
    const int total = buffer.getNumSamples(), chunk = (int) scratch.size();
    for (int start = 0; start < total; start += chunk)
    {
        const int n = juce::jmin (chunk, total - start);
        std::copy (mono + start, mono + start + n, scratch.data());
        engine.process (mono + start, scratch.data(), n, p);
    }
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
