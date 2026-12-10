// Dsp.h - the Snap Chorus engine. No JUCE needed, so it can be tested stand-alone.
//
// A normal chorus mixes in a copy of the signal whose delay is swept by a sine, so its playback speed glides
// smoothly above and below normal. Here the *speed* of the copy is a square wave instead: it snaps to the slow
// speed, holds it, then snaps to the fast speed, holds that, and so on. The delay therefore moves in straight
// ramps (a triangle) with sharp corners, and the pitch of the copy jumps between two fixed values.
//
//   SPEED  - how often the copy snaps between slow and fast (cycles per second)
//   PITCH  - how far the copy's speed snaps either side of normal (0 .. 30 %)
//   DEPTH  - how much of the copy is added to the untouched signal
//   LFO    - a sine that moves any of the three knobs above, each switched on or off (RATE sets how fast, AMOUNT how far)
//
// The left and right copies run half a cycle apart: when the left copy is slow the right one is fast.
// On a mono track both copies are mixed into the one output.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

namespace sc
{
constexpr float kMaxPitch       = 0.30f;   // PITCH knob range: the copy plays up to 30 % slower / 30 % faster than normal
constexpr float kDefaultPitch   = 0.04f;   // 4 % slower / faster = about -69 / +67 cents
constexpr float kBaseDelayMs    = 1.5f;    // shortest delay the copy ever has
constexpr float kMinSpeedHz     = 0.25f;
constexpr float kMaxSpeedHz     = 12.0f;
constexpr float kSpeedSkew      = 0.45f;   // the SPEED knob's response curve (also used so the LFO sweeps it evenly)
constexpr float kMinLfoHz       = 0.05f;
constexpr float kMaxLfoHz       = 10.0f;
constexpr float kLfoSkew        = 0.4f;

// each bit is one knob the LFO is switched on for; any mix is allowed, none means the LFO does nothing
enum LfoTargetBit { lfoSpeed = 1, lfoPitch = 2, lfoDepth = 4 };

struct Params
{
    float speedHz = 2.0f;
    float pitch   = kDefaultPitch;   // 0 .. kMaxPitch
    float depth   = 0.5f;            // 0 .. 1
    bool  bypass  = false;
    bool  monoSum = false;           // mono track: left and right copies are mixed into the one output (left channel)
    float lfoHz     = 0.5f;          // kMinLfoHz .. kMaxLfoHz
    float lfoAmount = 0.0f;          // 0 .. 1; at 1 a knob set to its middle is swept across its whole range
    int   lfoTargets = lfoDepth;     // bit mask of the knobs the LFO moves (lfoSpeed | lfoPitch | lfoDepth)
};

class Engine
{
public:
    std::atomic<float> peakIn[2]  { 0.f, 0.f };
    std::atomic<float> peakOut[2] { 0.f, 0.f };
    std::atomic<float> phaseShown { 0.f };          // 0 .. 1 position in the slow/fast cycle, for the display
    std::atomic<float> lfoShown   { 0.f };          // 0 .. 1 position in the LFO cycle, for the display

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        size_t n = 1;
        while ((double) n < sampleRate * 0.75) n <<= 1;     // longest delay needed is 30 % at 0.25 Hz = about 601 ms
        for (auto& b : buf) b.assign (n, 0.f);
        mask = (int) n - 1;
        w = 0;
        phase = 0.f;
        lfoPhase = 0.f;
        first = true;
    }

    void process (float* L, float* R, int n, const Params& p)
    {
        if (buf[0].empty()) return;
        const float targetSpeed = clampf (p.speedHz, kMinSpeedHz, kMaxSpeedHz);
        const float targetDepth = clampf (p.depth, 0.f, 1.f);
        const float targetPitch = clampf (p.pitch, 0.f, kMaxPitch);
        const float targetBypassGain = p.bypass ? 0.f : 1.f;
        if (first) { speed = targetSpeed; depth = targetDepth; pitch = targetPitch; bypassGain = targetBypassGain; first = false; }

        const float speedA = 1.f - std::exp (-1.f / (0.10f * fs));   // 100 ms glide when a knob moves
        const float depthA = 1.f - std::exp (-1.f / (0.02f * fs));   // 20 ms
        const float baseSamples = kBaseDelayMs * 0.001f * fs;
        const float lfoInc = clampf (p.lfoHz, kMinLfoHz, kMaxLfoHz) / fs;
        const float lfoAmt = clampf (p.lfoAmount, 0.f, 1.f);
        const float invSpeedSkew = 1.f / kSpeedSkew;
        float* ch[2] = { L, R };
        float pi[2] = { 0.f, 0.f }, po[2] = { 0.f, 0.f };

        for (int i = 0; i < n; ++i)
        {
            // knob values glide to their targets; the LFO is added afterwards so it is not smoothed away
            speed += speedA * (targetSpeed - speed);
            pitch += speedA * (targetPitch - pitch);
            depth += depthA * (targetDepth - depth);
            bypassGain += depthA * (targetBypassGain - bypassGain);

            lfoPhase += lfoInc;
            if (lfoPhase >= 1.f) lfoPhase -= 1.f;
            const float mod = lfoAmt * 0.5f * std::sin (6.2831853f * lfoPhase);   // +/- half the knob's travel at full amount

            float sEff = speed, pEff = pitch, dEff = depth;
            if (lfoAmt > 0.f)
            {
                if (p.lfoTargets & lfoSpeed)
                {
                    const float norm = std::pow ((speed - kMinSpeedHz) / (kMaxSpeedHz - kMinSpeedHz), kSpeedSkew);
                    sEff = kMinSpeedHz + (kMaxSpeedHz - kMinSpeedHz) * std::pow (clampf (norm + mod, 0.f, 1.f), invSpeedSkew);
                    sEff = std::max (sEff, kMinSpeedHz);
                }
                if (p.lfoTargets & lfoPitch)  pEff = clampf (pitch / kMaxPitch + mod, 0.f, 1.f) * kMaxPitch;
                if (p.lfoTargets & lfoDepth)  dEff = clampf (depth + mod, 0.f, 1.f);
            }
            dEff *= bypassGain;

            phase += sEff / fs;
            if (phase >= 1.f) phase -= 1.f;

            // Slow half-cycle: delay grows by `pitch` samples per sample. Fast half: it shrinks at the same rate.
            const float excursion = pEff * 0.5f * fs / sEff;   // samples travelled in one half-cycle

            float x[2], wet[2];
            for (int c = 0; c < 2; ++c)
            {
                x[c] = ch[c][i];
                buf[c][(size_t) (w & mask)] = x[c];

                float ph = phase + (c == 1 ? 0.5f : 0.f);
                if (ph >= 1.f) ph -= 1.f;
                const float tri = ph < 0.5f ? 2.f * ph : 2.f - 2.f * ph;
                wet[c] = readHermite (buf[c], (double) w - (double) (baseSamples + excursion * tri));
            }

            float y[2];
            if (p.monoSum)   // one output carrying both copies; their average keeps DEPTH meaning the same as on a stereo track
                y[0] = y[1] = x[0] + dEff * 0.5f * (wet[0] + wet[1]);
            else
            {
                y[0] = x[0] + dEff * wet[0];
                y[1] = x[1] + dEff * wet[1];
            }
            for (int c = 0; c < 2; ++c)
            {
                ch[c][i] = y[c];
                pi[c] = std::max (pi[c], std::abs (x[c]));
                po[c] = std::max (po[c], std::abs (y[c]));
            }
            ++w;
        }

        for (int c = 0; c < 2; ++c)
        {
            if (pi[c] > peakIn[c].load())   peakIn[c].store (pi[c]);
            if (po[c] > peakOut[c].load())  peakOut[c].store (po[c]);
        }
        phaseShown.store (phase);
        lfoShown.store (lfoPhase);
    }

private:
    static float clampf (float v, float lo, float hi) { return std::min (std::max (v, lo), hi); }

    float readHermite (const std::vector<float>& b, double pos) const
    {
        const double fl = std::floor (pos);
        const float f = (float) (pos - fl);
        const int i = (int) fl;
        const float ym = b[(size_t) ((i - 1) & mask)], y0 = b[(size_t) (i & mask)];
        const float y1 = b[(size_t) ((i + 1) & mask)], y2 = b[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (y1 - ym);
        const float c2 = ym - 2.5f * y0 + 2.f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + y0;
    }

    std::vector<float> buf[2];
    int mask = 0;
    int w = 0;
    float fs = 48000.f, phase = 0.f, lfoPhase = 0.f;
    float speed = 2.f, depth = 0.f, pitch = kDefaultPitch, bypassGain = 1.f;
    bool first = true;
};
} // namespace sc
