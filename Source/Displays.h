// Displays.h - the custom display components for Snap Chorus, in the same Pultec-style look as
// Phase Width 4 and AUTO AIUTO: recessed windows, lamp-coloured readouts, LED ladders.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Dsp.h"
#include "VintageArt.h"

namespace scui
{
using juce::Colour;
using juce::Graphics;

inline Colour cream()      { return Colour (0xfff0ecdc); }
inline Colour mutedCream() { return Colour (0xffc4c6bc); }
inline Colour amberLed()   { return Colour (0xffffad35); }
inline Colour greenLed()   { return Colour (0xff4fe05a); }

inline juce::Font boldFont (float size) { return juce::Font (juce::FontOptions (size, juce::Font::bold)); }

// ---------------------------------------------------------------------------------------------
// Shows what the copy is doing: its playback speed as a square wave, one cycle, left on the top
// row and right below it (half a cycle apart). A lamp sweeps along each trace as the cycle runs.
class SnapScope : public juce::Component
{
public:
    void setPitch (double amount01) { const float a = (float) amount01; if (std::abs (a - pitchAmount) > 1e-3f) { pitchAmount = a; repaint(); } }
    void setPhase (float p) { if (std::abs (p - phase) > 1e-4f) { phase = p; repaint(); } }

    void paint (Graphics& g) override
    {
        const auto win = getLocalBounds().toFloat().reduced (1.5f);
        vintage::drawWindow (g, win);
        g.saveState();
        g.reduceClipRegion (win.reduced (1.f).toNearestInt());
        g.setGradientFill (juce::ColourGradient (Colour (0xff1a1508), win.getCentreX(), win.getCentreY(), Colour (0xff060502), win.getX(), win.getY(), true));
        g.fillRect (win);

        const float left = win.getX() + 52.f, right = win.getRight() - 14.f, w = right - left;
        const float rowH = (win.getHeight() - 8.f) * 0.5f;

        // half-cycle and quarter markers
        for (int i = 0; i <= 4; ++i)
        {
            g.setColour (cream().withAlpha (i == 2 ? 0.30f : 0.12f));
            const float x = left + w * (float) i * 0.25f;
            g.drawLine (x, win.getY() + 3.f, x, win.getBottom() - 3.f, 1.f);
        }

        for (int row = 0; row < 2; ++row)
        {
            const float top = win.getY() + 4.f + (float) row * rowH;
            // the further PITCH is turned up, the further the two levels sit apart (never fully flat, so it stays readable)
            const float spread = 0.06f + 0.28f * juce::jlimit (0.f, 1.f, pitchAmount);
            const float hiY = top + rowH * (0.5f - spread), loY = top + rowH * (0.5f + spread);
            // left: slow (low) first half, fast (high) second half; right is the opposite
            const float firstY = row == 0 ? loY : hiY, secondY = row == 0 ? hiY : loY;

            juce::Path trace;
            trace.startNewSubPath (left, firstY);
            trace.lineTo (left + w * 0.5f, firstY);
            trace.lineTo (left + w * 0.5f, secondY);
            trace.lineTo (right, secondY);
            // the trace wraps round: snap back to the first level at the end of the cycle
            g.setColour (amberLed().withAlpha (0.18f));
            g.strokePath (trace, juce::PathStrokeType (5.f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
            g.setColour (amberLed().withAlpha (0.95f));
            g.strokePath (trace, juce::PathStrokeType (1.8f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));

            g.setFont (boldFont (9.f));
            g.setColour (mutedCream());
            g.drawText (row == 0 ? "L" : "R", (int) win.getX() + 6, (int) top, 14, (int) rowH, juce::Justification::centredLeft);
            g.setColour (mutedCream().withAlpha (0.7f));
            g.drawText ("FAST", (int) win.getX() + 14, (int) (top + rowH * 0.2f) - 6, 26, 12, juce::Justification::centredLeft);
            g.drawText ("SLOW", (int) win.getX() + 14, (int) (top + rowH * 0.8f) - 6, 26, 12, juce::Justification::centredLeft);

            // lamp riding the trace
            const float lx = left + w * phase;
            const float ly = (row == 0 ? (phase < 0.5f ? loY : hiY) : (phase < 0.5f ? hiY : loY));
            g.setColour (amberLed().withAlpha (0.28f));
            g.fillEllipse (lx - 8.f, ly - 8.f, 16.f, 16.f);
            g.setColour (Colour (0xffffe9b0));
            g.fillEllipse (lx - 3.5f, ly - 3.5f, 7.f, 7.f);
        }

        // playhead
        const float px = left + w * phase;
        g.setColour (cream().withAlpha (0.55f));
        g.drawLine (px, win.getY() + 3.f, px, win.getBottom() - 3.f, 1.2f);
        g.restoreState();
    }

private:
    float phase = 0.f, pitchAmount = 0.13f;
};

// ---------------------------------------------------------------------------------------------
// One cycle of the LFO sine with a lamp riding along it. The swing is drawn smaller as AMOUNT is turned down.
class LfoScope : public juce::Component
{
public:
    void setState (float phase01, float amount01)
    {
        if (std::abs (phase01 - phase) > 1e-3f || std::abs (amount01 - amount) > 1e-3f) { phase = phase01; amount = amount01; repaint(); }
    }
    void paint (Graphics& g) override
    {
        const auto win = getLocalBounds().toFloat().reduced (1.5f);
        vintage::drawWindow (g, win);
        g.saveState();
        g.reduceClipRegion (win.reduced (1.f).toNearestInt());
        g.setGradientFill (juce::ColourGradient (Colour (0xff1a1508), win.getCentreX(), win.getCentreY(), Colour (0xff060502), win.getX(), win.getY(), true));
        g.fillRect (win);

        const float left = win.getX() + 8.f, right = win.getRight() - 8.f, w = right - left;
        const float cy = win.getCentreY(), swing = (win.getHeight() * 0.5f - 7.f) * (0.18f + 0.82f * juce::jlimit (0.f, 1.f, amount));
        g.setColour (cream().withAlpha (0.14f));
        g.drawLine (left, cy, right, cy, 1.f);

        juce::Path wave;
        for (int i = 0; i <= 64; ++i)
        {
            const float t = (float) i / 64.f;
            const float x = left + w * t, y = cy - swing * std::sin (6.2831853f * t);
            if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
        }
        g.setColour (amberLed().withAlpha (amount > 0.001f ? 0.18f : 0.08f));
        g.strokePath (wave, juce::PathStrokeType (5.f));
        g.setColour (amberLed().withAlpha (amount > 0.001f ? 0.95f : 0.45f));
        g.strokePath (wave, juce::PathStrokeType (1.8f));

        const float lx = left + w * phase, ly = cy - swing * std::sin (6.2831853f * phase);
        g.setColour (amberLed().withAlpha (0.28f));
        g.fillEllipse (lx - 7.f, ly - 7.f, 14.f, 14.f);
        g.setColour (Colour (0xffffe9b0));
        g.fillEllipse (lx - 3.f, ly - 3.f, 6.f, 6.f);
        g.restoreState();
    }
private:
    float phase = 0.f, amount = 0.f;
};

// ---------------------------------------------------------------------------------------------
// Vertical peak meter as an LED ladder, -60 .. 0 dB
class LevelMeter : public juce::Component
{
public:
    void setLevel (float lin)
    {
        const float d = lin > 1e-6f ? 20.f * std::log10 (lin) : -90.f;
        const int oldSeg = segmentFor (db), newSeg = segmentFor (d);
        db = d;
        if (oldSeg != newSeg) repaint();
    }
    void paint (Graphics& g) override
    {
        vintage::drawLedBar (g, getLocalBounds().toFloat().reduced (1.f), juce::jlimit (-60.f, 0.f, db), -100.f);
    }
private:
    static int segmentFor (float d) { return (int) std::floor ((juce::jlimit (-60.f, 0.f, d) + 60.f) / 2.f); }
    float db = -90.f;
};
} // namespace scui
