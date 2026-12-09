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
//
// The left and right copies run half a cycle apart: when the left copy is slow the right one is fast.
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

struct Params
{
    float speedHz = 2.0f;
    float pitch   = kDefaultPitch;   // 0 .. kMaxPitch
    float depth   = 0.5f;     // 0 .. 1
    bool  bypass  = false;
};

class Engine
{
public:
    std::atomic<float> peakIn[2]  { 0.f, 0.f };
    std::atomic<float> peakOut[2] { 0.f, 0.f };
    std::atomic<float> phaseShown { 0.f };          // 0 .. 1 position in the slow/fast cycle, for the display

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        size_t n = 1;
        while ((double) n < sampleRate * 0.75) n <<= 1;     // longest delay needed is 30 % at 0.25 Hz = about 601 ms
        for (auto& b : buf) b.assign (n, 0.f);
        mask = (int) n - 1;
        w = 0;
        phase = 0.f;
        first = true;
    }

    void process (float* L, float* R, int n, const Params& p)
    {
        if (buf[0].empty()) return;
        const float targetSpeed = std::min (std::max (p.speedHz, kMinSpeedHz), kMaxSpeedHz);
        const float targetDepth = p.bypass ? 0.f : std::min (std::max (p.depth, 0.f), 1.f);
        const float targetPitch = std::min (std::max (p.pitch, 0.f), kMaxPitch);
        if (first) { speed = targetSpeed; depth = targetDepth; pitch = targetPitch; first = false; }

        const float speedA = 1.f - std::exp (-1.f / (0.10f * fs));   // 100 ms glide when the knob moves
        const float depthA = 1.f - std::exp (-1.f / (0.02f * fs));   // 20 ms
        const float baseSamples = kBaseDelayMs * 0.001f * fs;
        float* ch[2] = { L, R };
        float pi[2] = { 0.f, 0.f }, po[2] = { 0.f, 0.f };

        for (int i = 0; i < n; ++i)
        {
            speed += speedA * (targetSpeed - speed);
            depth += depthA * (targetDepth - depth);
            pitch += speedA * (targetPitch - pitch);
            phase += speed / fs;
            if (phase >= 1.f) phase -= 1.f;

            // Slow half-cycle: delay grows by `pitch` samples per sample. Fast half: it shrinks at the same rate.
            const float excursion = pitch * 0.5f * fs / speed;   // samples travelled in one half-cycle

            for (int c = 0; c < 2; ++c)
            {
                const float x = ch[c][i];
                buf[c][(size_t) (w & mask)] = x;

                float ph = phase + (c == 1 ? 0.5f : 0.f);
                if (ph >= 1.f) ph -= 1.f;
                const float tri = ph < 0.5f ? 2.f * ph : 2.f - 2.f * ph;
                const float wet = readHermite (buf[c], (double) w - (double) (baseSamples + excursion * tri));

                const float y = x + depth * wet;
                ch[c][i] = y;
                pi[c] = std::max (pi[c], std::abs (x));
                po[c] = std::max (po[c], std::abs (y));
            }
            ++w;
        }

        for (int c = 0; c < 2; ++c)
        {
            if (pi[c] > peakIn[c].load())   peakIn[c].store (pi[c]);
            if (po[c] > peakOut[c].load())  peakOut[c].store (po[c]);
        }
        phaseShown.store (phase);
    }

private:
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
    float fs = 48000.f, phase = 0.f, speed = 2.f, depth = 0.f, pitch = kDefaultPitch;
    bool first = true;
};
} // namespace sc
