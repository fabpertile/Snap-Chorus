#pragma once
#include "PluginProcessor.h"
#include "Displays.h"
#include "VintageArt.h"

namespace scskin
{
// The whole interface is laid out on this fixed canvas and scaled to the window.
constexpr int kBaseW = 982, kBaseH = 472;
}

// Same look as Phase Width 4 and AUTO AIUTO: hammertone panel, bakelite knobs, lamp-lit plates, engraved lettering.
class SnapChorusLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SnapChorusLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawLabel (juce::Graphics&, juce::Label&) override;
    void drawCornerResizer (juce::Graphics&, int, int, bool, bool) override;
};

// All controls and displays, laid out in base coordinates (scskin::kBaseW x kBaseH).
class SnapChorusContent : public juce::Component, private juce::Timer
{
public:
    explicit SnapChorusContent (SnapChorusProcessor&);
    ~SnapChorusContent() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    // engraved captions are painted, not separate Label components
    struct Caption { juce::String text; juce::Rectangle<float> area; juce::Justification just; float size; bool muted; };

    void timerCallback() override;
    void styleDial (juce::Slider&, int boxW = 84);
    void setLfoTarget (int index);

    SnapChorusProcessor& proc;
    std::vector<Caption> captions;

    juce::Slider speed, pitch, depth;
    std::unique_ptr<SliderAtt> aSpeed, aPitch, aDepth;
    scui::SnapScope scope;

    // LFO: rate and amount knobs, a scope, and a three-way selector (one plate lit) for the knob it moves
    juce::Slider lfoRate, lfoAmount;
    std::unique_ptr<SliderAtt> aLfoRate, aLfoAmount;
    scui::LfoScope lfoScope;
    juce::TextButton lfoTargetBtn[3] { juce::TextButton ("SPEED"), juce::TextButton ("PITCH"), juce::TextButton ("DEPTH") };
    std::unique_ptr<juce::ParameterAttachment> aLfoTarget;

    juce::Label inDb, outDb;
    juce::ToggleButton bypass { "BYPASS" };
    std::unique_ptr<ButtonAtt> aBypass;
    scui::LevelMeter inMeter[2], outMeter[2];
    float inHold[2] = { 0, 0 }, outHold[2] = { 0, 0 };

    // hammertone panel: made once, redrawn scaled while the window is being dragged, re-made sharp afterwards
    juce::Image panelTexture;
    float panelScale = 0.f, pendingScale = 0.f;
    int settleTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SnapChorusContent)
};

// The plugin window: a scaled copy of the content, resizable from the bottom-right corner or by the host.
class SnapChorusEditor : public juce::AudioProcessorEditor
{
public:
    explicit SnapChorusEditor (SnapChorusProcessor&);
    ~SnapChorusEditor() override;
    void resized() override;

private:
    SnapChorusLookAndFeel look;
    SnapChorusContent content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SnapChorusEditor)
};
