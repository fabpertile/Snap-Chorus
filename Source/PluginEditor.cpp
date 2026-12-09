#include "PluginEditor.h"

using juce::String;
using scui::cream;
using scui::mutedCream;
using scui::amberLed;

namespace
{
// layout, in base coordinates
constexpr int kBayTop = 100, kBayH = 330, kBayLeft = 24, kPad = 14;
constexpr int kMainBayW = 472;
constexpr int kLfoBayX = kBayLeft + kMainBayW + 12, kLfoBayW = 210;         // 508
constexpr int kRightBayX = kLfoBayX + kLfoBayW + 12;                        // 730
constexpr int kRightBayW = scskin::kBaseW - 24 - kRightBayX;                // 228

juce::Colour lampFor (const String& text)
{
    if (text.containsIgnoreCase ("BYPASS")) return juce::Colour (0xffff4a30);   // red
    return juce::Colour (0xffffa83a);                                           // amber
}
}

// ================================================================================================ look and feel

SnapChorusLookAndFeel::SnapChorusLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, cream());
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff292a22));
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xffb9bcbc).withAlpha (0.8f));
    setColour (juce::Label::textColourId, cream());
    setColour (juce::TextButton::textColourOffId, cream());
    setColour (juce::TextButton::textColourOnId, juce::Colour (0xff201d15));
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff10120f));
    setColour (juce::TextEditor::textColourId, cream());
    setColour (juce::TextEditor::highlightColourId, amberLed().withAlpha (0.4f));
    setColour (juce::TextEditor::outlineColourId, juce::Colour (0xffb9bcbc));
    setColour (juce::TextEditor::focusedOutlineColourId, amberLed());
    setColour (juce::CaretComponent::caretColourId, amberLed());
}

void SnapChorusLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
{
    const auto bounds = label.getLocalBounds().toFloat();
    const bool inSliderBox = dynamic_cast<juce::Slider*> (label.getParentComponent()) != nullptr;
    if (inSliderBox || label.getProperties().contains ("window"))
    {
        vintage::drawWindow (g, bounds.reduced (1.5f, 1.5f));
        if (! label.isBeingEdited())
        {
            g.setColour (label.findColour (juce::Label::textColourId));
            g.setFont (scui::boldFont (inSliderBox ? 13.0f : 11.5f));
            g.drawText (label.getText(), label.getLocalBounds(), juce::Justification::centred, false);
        }
        return;
    }
    vintage::drawEngraved (g, label.getText(), bounds, label.getJustificationType(),
                           label.findColour (juce::Label::textColourId), label.getFont());
}

void SnapChorusLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                              float sliderPos, float startAngle, float endAngle, juce::Slider&)
{
    vintage::drawKnob (g, juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height),
                       sliderPos, startAngle, endAngle, 0u, vintage::KnobScale::numerals);
}

void SnapChorusLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&, bool hovered, bool down)
{
    vintage::drawPlate (g, button.getLocalBounds().toFloat().reduced (2.5f), button.getToggleState(), hovered, down,
                        lampFor (button.getButtonText()));
}

void SnapChorusLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool down)
{
    vintage::drawLegend (g, button.getLocalBounds(), button.getButtonText(), button.getToggleState() || down,
                         lampFor (button.getButtonText()));
}

void SnapChorusLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool highlighted, bool down)
{
    // drawn directly; the stock tick-box path is avoided (it was implicated in the Nuendo editor-construction crash in AUTO AIUTO)
    const auto lamp = lampFor (button.getButtonText());
    vintage::drawPlate (g, button.getLocalBounds().toFloat().reduced (2.5f), button.getToggleState(), highlighted, down, lamp);
    vintage::drawLegend (g, button.getLocalBounds(), button.getButtonText(), button.getToggleState() || down, lamp);
}

void SnapChorusLookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool, bool)
{
    vintage::drawCornerGrip (g, w, h);
}

// ================================================================================================ content

void SnapChorusContent::styleDial (juce::Slider& s, int boxW)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, boxW, 22);
    addAndMakeVisible (s);
}

void SnapChorusContent::setLfoTarget (int index)
{
    if (aLfoTarget != nullptr) aLfoTarget->setValueAsCompleteGesture ((float) index);
}

SnapChorusContent::SnapChorusContent (SnapChorusProcessor& p) : proc (p)
{
    styleDial (speed);
    styleDial (pitch);
    styleDial (depth);
    aSpeed = std::make_unique<SliderAtt> (proc.apvts, "speed", speed);
    aPitch = std::make_unique<SliderAtt> (proc.apvts, "pitch", pitch);
    aDepth = std::make_unique<SliderAtt> (proc.apvts, "depth", depth);
    speed.setDoubleClickReturnValue (true, 2.0);
    pitch.setDoubleClickReturnValue (true, (double) sc::kDefaultPitch);
    depth.setDoubleClickReturnValue (true, 0.5);

    addAndMakeVisible (scope);

    styleDial (lfoRate, 88);
    styleDial (lfoAmount, 88);
    aLfoRate = std::make_unique<SliderAtt> (proc.apvts, "lfoRate", lfoRate);
    aLfoAmount = std::make_unique<SliderAtt> (proc.apvts, "lfoAmount", lfoAmount);
    lfoRate.setDoubleClickReturnValue (true, 0.5);
    lfoAmount.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (lfoScope);
    for (int i = 0; i < 3; ++i)
    {
        auto& b = lfoTargetBtn[i];
        b.setClickingTogglesState (false);
        b.onClick = [this, i] { setLfoTarget (i); };
        addAndMakeVisible (b);
    }
    aLfoTarget = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter ("lfoTarget"), [this] (float v)
    {
        const int idx = juce::roundToInt (v);
        for (int i = 0; i < 3; ++i) lfoTargetBtn[i].setToggleState (i == idx, juce::dontSendNotification);
    });
    aLfoTarget->sendInitialUpdate();

    for (int c = 0; c < 2; ++c) { addAndMakeVisible (inMeter[c]); addAndMakeVisible (outMeter[c]); }
    for (auto* l : { &inDb, &outDb })
    {
        l->getProperties().set ("window", true);
        l->setJustificationType (juce::Justification::centred);
        l->setColour (juce::Label::textColourId, cream());
        l->setText ("-inf", juce::dontSendNotification);
        addAndMakeVisible (*l);
    }

    addAndMakeVisible (bypass);
    aBypass = std::make_unique<ButtonAtt> (proc.apvts, "bypass", bypass);

    setSize (scskin::kBaseW, scskin::kBaseH);   // only now: setSize() calls resized(), which needs every control to exist
    startTimerHz (30);
}

SnapChorusContent::~SnapChorusContent() { stopTimer(); }

void SnapChorusContent::paint (juce::Graphics& g)
{
    // Hammertone relic paint is generated once and cached. While the window is being dragged the cached
    // image is simply drawn scaled; a sharp one is made at the new size shortly after the dragging stops.
    const float phys = juce::jlimit (1.0f, 3.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
    const float want = std::round (phys * 2.0f) / 2.0f;
    if (! panelTexture.isValid())
    {
        panelTexture = vintage::makeHammertonePanel (scskin::kBaseW, scskin::kBaseH, want);
        panelScale = pendingScale = want;
    }
    else if (want != panelScale)
    {
        pendingScale = want;
        settleTicks = 8;
    }
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (panelTexture, getLocalBounds().toFloat());

    const float W = (float) scskin::kBaseW, H = (float) scskin::kBaseH;
    for (auto point : { juce::Point<float> (31, 31), juce::Point<float> (W - 31, 31),
                        juce::Point<float> (31, H - 31), juce::Point<float> (W - 31, H - 31) })
        vintage::drawScrew (g, point, 8.5f, point.x * 0.037f + point.y * 0.011f);

    // engraved, paint-filled lettering
    const juce::Font big = scui::boldFont (30.0f).withExtraKerningFactor (0.07f);
    vintage::drawEngraved (g, "SNAP CHORUS", juce::Rectangle<float> (58, 20, 380, 42), juce::Justification::left, cream().withAlpha (0.95f), big);
    vintage::drawEngraved (g, "FABIO PERTILE", juce::Rectangle<float> (W - 438, 20, 380, 42), juce::Justification::right, cream().withAlpha (0.95f), big);
    vintage::drawEngraved (g, "CHORUS THAT SNAPS BETWEEN SLOW AND FAST", juce::Rectangle<float> (60, 61, 420, 20), juce::Justification::left, mutedCream(),
                           scui::boldFont (11.0f).withExtraKerningFactor (0.08f));
    vintage::drawEngraved (g, "BUILD " __DATE__ " " __TIME__ " UTC", juce::Rectangle<float> (60, H - 30, 400, 14), juce::Justification::left,
                           mutedCream().withAlpha (0.6f), scui::boldFont (8.5f).withExtraKerningFactor (0.05f));

    vintage::drawRecessedBay (g, juce::Rectangle<float> ((float) kBayLeft, (float) kBayTop, (float) kMainBayW, (float) kBayH));
    vintage::drawRecessedBay (g, juce::Rectangle<float> ((float) kLfoBayX, (float) kBayTop, (float) kLfoBayW, (float) kBayH));
    vintage::drawRecessedBay (g, juce::Rectangle<float> ((float) kRightBayX, (float) kBayTop, (float) kRightBayW, (float) kBayH));

    for (const auto& c : captions)
        vintage::drawEngraved (g, c.text, c.area, c.just, c.muted ? mutedCream() : cream(),
                               scui::boldFont (c.size).withExtraKerningFactor (0.04f));
}

void SnapChorusContent::resized()
{
    captions.clear();
    using J = juce::Justification;
    auto cap = [this] (const String& text, int x, int y, int w, int h, J just, float size, bool muted = false)
    {
        captions.push_back ({ text, juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h), just, size, muted });
    };

    // main bay: the copy's playback speed on top, the two knobs below
    const int x = kBayLeft + kPad, inner = kMainBayW - 2 * kPad;
    int y = kBayTop + 12;
    cap ("PLAYBACK SPEED OF THE SECOND SIGNAL", x, y, inner, 14, J::left, 10.5f);
    cap ("ONE SNAP CYCLE", x, y, inner, 14, J::right, 9.f, true);
    y += 18;
    scope.setBounds (x, y, inner, 84);
    y += 98;

    const int knobW = 150, knobH = 172;
    const int cxSpeed = kBayLeft + kMainBayW / 6, cxPitch = kBayLeft + kMainBayW / 2, cxDepth = kBayLeft + kMainBayW * 5 / 6;
    cap ("SPEED", cxSpeed - 60, y, 120, 16, J::centred, 12.f);
    cap ("PITCH", cxPitch - 60, y, 120, 16, J::centred, 12.f);
    cap ("DEPTH", cxDepth - 60, y, 120, 16, J::centred, 12.f);
    y += 18;
    speed.setBounds (cxSpeed - knobW / 2, y, knobW, knobH);
    pitch.setBounds (cxPitch - knobW / 2, y, knobW, knobH);
    depth.setBounds (cxDepth - knobW / 2, y, knobW, knobH);

    // LFO bay: scope, RATE and AMOUNT knobs, and the three plates that choose what it moves
    {
        const int lx = kLfoBayX + kPad, lw = kLfoBayW - 2 * kPad;
        cap ("LFO", lx, kBayTop + 12, lw, 16, J::left, 11.f);
        cap ("SINE", lx, kBayTop + 13, lw, 14, J::right, 9.f, true);
        lfoScope.setBounds (lx, kBayTop + 30, lw, 60);
        const int cx1 = lx + lw / 4, cx2 = lx + lw * 3 / 4;
        cap ("RATE", cx1 - 40, kBayTop + 98, 80, 14, J::centred, 10.5f);
        cap ("AMOUNT", cx2 - 40, kBayTop + 98, 80, 14, J::centred, 10.5f);
        lfoRate.setBounds (cx1 - 48, kBayTop + 112, 96, 128);
        lfoAmount.setBounds (cx2 - 48, kBayTop + 112, 96, 128);
        cap ("MODULATES", lx, kBayTop + 246, lw, 14, J::centred, 9.5f, true);
        for (int i = 0; i < 3; ++i)
            lfoTargetBtn[i].setBounds (lx + i * 62, kBayTop + 264, 58, 40);
    }

    // right-hand panel
    const int rx = kRightBayX, rw = kRightBayW;
    const int inCx = rx + rw / 4, outCx = rx + rw * 3 / 4;
    cap ("INPUT", inCx - 50, kBayTop + 12, 100, 16, J::centred, 11.f);
    cap ("OUTPUT", outCx - 50, kBayTop + 12, 100, 16, J::centred, 11.f);
    const int mTop = kBayTop + 36, mH = 180;
    for (int c = 0; c < 2; ++c)
    {
        inMeter[c].setBounds (inCx - 33 + c * 36, mTop, 30, mH);
        outMeter[c].setBounds (outCx - 33 + c * 36, mTop, 30, mH);
        cap (c == 0 ? "L" : "R", inCx - 33 + c * 36, mTop + mH + 2, 30, 14, J::centred, 10.f);
        cap (c == 0 ? "L" : "R", outCx - 33 + c * 36, mTop + mH + 2, 30, 14, J::centred, 10.f);
    }
    cap ("PEAK DB", inCx - 50, mTop + mH + 18, 100, 14, J::centred, 9.f, true);
    cap ("PEAK DB", outCx - 50, mTop + mH + 18, 100, 14, J::centred, 9.f, true);
    inDb.setBounds (inCx - 54, mTop + mH + 34, 108, 24);
    outDb.setBounds (outCx - 54, mTop + mH + 34, 108, 24);

    bypass.setBounds (rx + (rw - 180) / 2, mTop + mH + 70, 180, 44);
}

void SnapChorusContent::timerCallback()
{
    if (settleTicks > 0 && --settleTicks == 0 && pendingScale != panelScale)
    {
        panelTexture = vintage::makeHammertonePanel (scskin::kBaseW, scskin::kBaseH, pendingScale);
        panelScale = pendingScale;
        repaint();
    }

    scope.setPitch (pitch.getValue() / (double) sc::kMaxPitch);
    scope.setPhase (proc.engine.phaseShown.load());
    lfoScope.setState (proc.engine.lfoShown.load(), (float) lfoAmount.getValue());

    const float dt = 1.f / 30.f;
    auto& e = proc.engine;
    for (int c = 0; c < 2; ++c)
    {
        const float pi = e.peakIn[c].exchange (0.f), po = e.peakOut[c].exchange (0.f);
        inHold[c] = std::max (pi, inHold[c] * std::pow (10.f, -20.f * dt / 20.f));      // fall at 20 dB per second
        outHold[c] = std::max (po, outHold[c] * std::pow (10.f, -20.f * dt / 20.f));
        inMeter[c].setLevel (inHold[c]);  outMeter[c].setLevel (outHold[c]);
    }
    auto fmt = [] (float a, float b)
    {
        auto one = [] (float v) { return v > 1e-5f ? String (20.f * std::log10 (v), 1) : String ("-inf"); };
        return one (a) + "   " + one (b);
    };
    inDb.setText (fmt (inHold[0], inHold[1]), juce::dontSendNotification);
    outDb.setText (fmt (outHold[0], outHold[1]), juce::dontSendNotification);
}

// ================================================================================================ editor window

namespace
{
float lastScale = 0.f;   // kept for the next time the window is opened in this session

float defaultScale()
{
    if (lastScale > 0.f) return lastScale;
    float s = 1.f;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        s = juce::jmin ((float) (d->userArea.getHeight() - 90) / (float) scskin::kBaseH,
                        (float) (d->userArea.getWidth() - 40) / (float) scskin::kBaseW);
    return juce::jlimit (0.5f, 1.0f, s);
}
}

SnapChorusEditor::SnapChorusEditor (SnapChorusProcessor& p) : AudioProcessorEditor (&p), content (p)
{
    const float s = defaultScale();        // before anything below can resize the editor and overwrite lastScale
    setLookAndFeel (&look);
    addAndMakeVisible (content);
    content.setBounds (0, 0, scskin::kBaseW, scskin::kBaseH);

    setResizable (true, true);
    setResizeLimits (scskin::kBaseW / 2, scskin::kBaseH / 2, scskin::kBaseW * 2, scskin::kBaseH * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) scskin::kBaseW / (double) scskin::kBaseH);

    setSize (juce::roundToInt ((float) scskin::kBaseW * s), juce::roundToInt ((float) scskin::kBaseH * s));
}

SnapChorusEditor::~SnapChorusEditor() { setLookAndFeel (nullptr); }

void SnapChorusEditor::resized()
{
    const float s = (float) getWidth() / (float) scskin::kBaseW;
    content.setTransform (juce::AffineTransform::scale (s));
    lastScale = s;
}
