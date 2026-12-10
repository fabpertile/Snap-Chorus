// Stand-alone tests of the Snap Chorus engine (no JUCE needed):
//   g++ -O2 -std=c++17 -I../Source test_dsp.cpp -o test_dsp && ./test_dsp
#include "Dsp.h"
#include <cstdio>
#include <vector>

static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++fails; std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); } else { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static void run (sc::Engine& e, std::vector<float>& L, std::vector<float>& R, const sc::Params& p)
{
    const int block = 256;
    for (size_t i = 0; i < L.size(); i += block)
        e.process (L.data() + i, R.data() + i, (int) std::min<size_t> (block, L.size() - i), p);
}

// frequency of a sine-like signal between samples a and b, from interpolated rising zero crossings
static double freqOf (const std::vector<float>& x, int a, int b, double fs)
{
    double first = -1, last = -1; int count = 0;
    for (int i = a + 1; i < b; ++i)
        if (x[(size_t) i - 1] < 0.f && x[(size_t) i] >= 0.f)
        {
            const double t = (double) i - 1 + (double) -x[(size_t) i - 1] / (double) (x[(size_t) i] - x[(size_t) i - 1]);
            if (first < 0) first = t;
            last = t; ++count;
        }
    return count < 2 ? 0.0 : (double) (count - 1) * fs / (last - first);
}

int main()
{
    const double fs = 48000.0, tone = 1000.0;
    const int N = (int) (fs * 2.0);
    auto makeSine = [&] { std::vector<float> s ((size_t) N); for (int i = 0; i < N; ++i) s[(size_t) i] = 0.5f * (float) std::sin (2.0 * M_PI * tone * i / fs); return s; };

    // 1. depth 0 -> output equals input exactly
    {
        sc::Engine e; e.prepare (fs); sc::Params p; p.depth = 0.f;
        auto L = makeSine(), R = makeSine(); const auto L0 = L;
        run (e, L, R, p);
        double err = 0; for (int i = 0; i < N; ++i) err = std::max (err, (double) std::abs (L[(size_t) i] - L0[(size_t) i]));
        CHECK (err < 1e-6, "depth 0 = unity (max error %.2g)", err);
    }

    // 2. bypass with depth up -> output equals input
    {
        sc::Engine e; e.prepare (fs); sc::Params p; p.depth = 1.f; p.bypass = true;
        auto L = makeSine(), R = makeSine(); const auto L0 = L;
        run (e, L, R, p);
        double err = 0; for (int i = 0; i < N; ++i) err = std::max (err, (double) std::abs (L[(size_t) i] - L0[(size_t) i]));
        CHECK (err < 1e-6, "bypass = unity (max error %.2g)", err);
    }

    // 3. the copy really snaps between 4 % slow and 4 % fast, left and right in opposite halves
    {
        sc::Engine e; e.prepare (fs); sc::Params p; p.depth = 1.f; p.speedHz = 2.f;
        auto L = makeSine(), R = makeSine(); const auto in = L;
        run (e, L, R, p);
        std::vector<float> wetL ((size_t) N), wetR ((size_t) N);
        for (int i = 0; i < N; ++i) { wetL[(size_t) i] = L[(size_t) i] - in[(size_t) i]; wetR[(size_t) i] = R[(size_t) i] - in[(size_t) i]; }
        // 2 Hz: slow half = 0.5 .. 0.75 s, fast half = 0.75 .. 1.0 s (second cycle, delay line already full)
        const int slowA = (int) (0.55 * fs), slowB = (int) (0.70 * fs), fastA = (int) (0.80 * fs), fastB = (int) (0.95 * fs);
        const double lSlow = freqOf (wetL, slowA, slowB, fs) / tone, lFast = freqOf (wetL, fastA, fastB, fs) / tone;
        const double rSlow = freqOf (wetR, fastA, fastB, fs) / tone, rFast = freqOf (wetR, slowA, slowB, fs) / tone;
        CHECK (std::abs (lSlow - 0.96) < 0.004, "left copy, slow half: speed x%.4f (want 0.96)", lSlow);
        CHECK (std::abs (lFast - 1.04) < 0.004, "left copy, fast half: speed x%.4f (want 1.04)", lFast);
        CHECK (std::abs (rSlow - 0.96) < 0.004, "right copy slow while left is fast: x%.4f (want 0.96)", rSlow);
        CHECK (std::abs (rFast - 1.04) < 0.004, "right copy fast while left is slow: x%.4f (want 1.04)", rFast);

        // the snap must be a change of pitch, not a click: the copy has no jump in its waveform
        double maxStep = 0; for (int i = (int) fs; i < N; ++i) maxStep = std::max (maxStep, (double) std::abs (wetL[(size_t) i] - wetL[(size_t) i - 1]));
        const double sineStep = 2.0 * M_PI * tone * 1.04 / fs * 0.5;
        CHECK (maxStep < sineStep * 1.05, "no clicks at the snap (largest step %.4f, a pure 1.04x sine would be %.4f)", maxStep, sineStep);
    }

    // 3b. PITCH at its maximum: +/-30 % at 2 Hz, and the worst case for the delay line, 30 % at 0.25 Hz (about 600 ms of delay)
    for (float hz : { 2.f, 0.25f })
    {
        sc::Engine e; e.prepare (fs); sc::Params p; p.depth = 1.f; p.speedHz = hz; p.pitch = sc::kMaxPitch;
        const int M = (int) (fs * (hz < 1.f ? 6.5 : 2.0));
        std::vector<float> L ((size_t) M), R ((size_t) M), in ((size_t) M), wet ((size_t) M);
        for (int i = 0; i < M; ++i) in[(size_t) i] = L[(size_t) i] = R[(size_t) i] = 0.5f * (float) std::sin (2.0 * M_PI * tone * i / fs);
        run (e, L, R, p);
        for (int i = 0; i < M; ++i) wet[(size_t) i] = L[(size_t) i] - in[(size_t) i];
        const double half = 0.5 / hz;                 // seconds in one slow (or fast) half-cycle
        double slowT, fastT;
        if (hz < 1.f) { slowT = 2.0 * half + 0.5;  fastT = 1.0 * half + 0.5; }   // slow: 2nd cycle's slow half starts at 4 s; fast: 2 .. 4 s
        else          { slowT = 2.0 * half + 0.05; fastT = 3.0 * half + 0.05; }
        const int w = (int) (fs * (hz < 1.f ? 1.0 : 0.15));
        const double slowF = freqOf (wet, (int) (slowT * fs), (int) (slowT * fs) + w, fs) / tone;
        const double fastF = freqOf (wet, (int) (fastT * fs), (int) (fastT * fs) + w, fs) / tone;
        CHECK (std::abs (slowF - 0.70) < 0.01, "%.2f Hz, pitch 30 %%: slow half speed x%.3f (want 0.70)", hz, slowF);
        CHECK (std::abs (fastF - 1.30) < 0.01, "%.2f Hz, pitch 30 %%: fast half speed x%.3f (want 1.30)", hz, fastF);
        double maxStep = 0; for (int i = (int) fs; i < M; ++i) maxStep = std::max (maxStep, (double) std::abs (wet[(size_t) i] - wet[(size_t) i - 1]));
        const double sineStep = 2.0 * M_PI * tone * 1.30 / fs * 0.5;
        CHECK (maxStep < sineStep * 1.05, "%.2f Hz, pitch 30 %%: no clicks at the snap (largest step %.4f, limit %.4f)", hz, maxStep, sineStep * 1.05);
    }

    // 3c. PITCH 0 means no pitch change at all: the copy is a plain fixed delay of the signal
    {
        sc::Engine e; e.prepare (fs); sc::Params p; p.depth = 1.f; p.pitch = 0.f;
        auto L = makeSine(), R = makeSine(); const auto in = L;
        run (e, L, R, p);
        std::vector<float> wet ((size_t) N);
        for (int i = 0; i < N; ++i) wet[(size_t) i] = L[(size_t) i] - in[(size_t) i];
        const double f = freqOf (wet, (int) (0.5 * fs), (int) (1.5 * fs), fs) / tone;
        CHECK (std::abs (f - 1.0) < 0.0005, "pitch 0: copy stays at x%.5f (want 1.0)", f);
    }

    // 4. speed knob really sets the rate: count snaps at 5 Hz
    {
        sc::Engine e; e.prepare (fs); sc::Params p; p.depth = 1.f; p.speedHz = 5.f;
        auto L = makeSine(), R = makeSine(); const auto in = L;
        run (e, L, R, p);
        std::vector<float> wet ((size_t) N);
        for (int i = 0; i < N; ++i) wet[(size_t) i] = L[(size_t) i] - in[(size_t) i];
        int snaps = 0; bool wasSlow = false; bool seen = false;
        for (int t = (int) (0.5 * fs); t + 2000 < N; t += 2000)
        {
            const bool slow = freqOf (wet, t, t + 2000, fs) < tone;
            if (seen && slow != wasSlow) ++snaps;
            wasSlow = slow; seen = true;
        }
        // 1.5 s of signal at 5 Hz = 15 snaps (windows of 41 ms are shorter than the 100 ms half-cycle)
        CHECK (snaps >= 13 && snaps <= 16, "5 Hz speed gives %d snaps in 1.5 s (want about 15)", snaps);
    }

    // 5. moving the controls while running stays finite and bounded
    {
        sc::Engine e; e.prepare (fs); sc::Params p; p.depth = 1.f;
        auto L = makeSine(), R = makeSine();
        for (int blk = 0; blk < N / 256; ++blk)
        {
            p.speedHz = (blk % 2) ? 0.25f : 12.f; p.depth = (blk % 3) / 2.f; p.bypass = (blk % 7) == 0;
            e.process (L.data() + blk * 256, R.data() + blk * 256, 256, p);
        }
        bool ok = true; for (int i = 0; i < N; ++i) if (! std::isfinite (L[(size_t) i]) || std::abs (L[(size_t) i]) > 1.2f) ok = false;
        CHECK (ok, "stays finite and below +/-1.2 under heavy control changes");
    }

    // 6. level readings
    {
        sc::Engine e; e.prepare (fs); sc::Params p; p.depth = 0.f;
        std::vector<float> L (1024, 0.25f), R (1024, -0.5f);
        e.process (L.data(), R.data(), 1024, p);
        CHECK (std::abs (e.peakIn[0].load() - 0.25f) < 1e-6f && std::abs (e.peakIn[1].load() - 0.5f) < 1e-6f, "input peaks read %.2f / %.2f", e.peakIn[0].load(), e.peakIn[1].load());
    }

    // 7. LFO on DEPTH: knob at 50 %, amount 100 % -> depth swings 0 .. 100 % once per LFO cycle
    {
        sc::Engine e; e.prepare (fs); sc::Params p; p.depth = 0.5f; p.lfoTargets = sc::lfoDepth; p.lfoHz = 1.f; p.lfoAmount = 1.f;
        auto L = makeSine(), R = makeSine(); const auto in = L;
        run (e, L, R, p);
        auto wetPeak = [&] (double t0, double t1) { double m = 0; for (int i = (int) (t0 * fs); i < (int) (t1 * fs); ++i) m = std::max (m, (double) std::abs (L[(size_t) i] - in[(size_t) i])); return m; };
        const double top = wetPeak (1.20, 1.30), bottom = wetPeak (1.70, 1.80);   // LFO peak at 1.25 s, trough at 1.75 s
        CHECK (top > 0.40 && bottom < 0.03, "LFO on depth: wet peaks %.3f at the top of the sweep, %.3f at the bottom (sine is 0.5)", top, bottom);
    }

    // 8. LFO amount 0 changes nothing, whatever it is aimed at
    for (int target = 0; target < 3; ++target)
    {
        sc::Engine a, b; a.prepare (fs); b.prepare (fs); sc::Params pa, pb; pa.depth = pb.depth = 1.f;
        pb.lfoTargets = 1 << target; pb.lfoHz = 7.f; pb.lfoAmount = 0.f;
        auto La = makeSine(), Ra = makeSine(), Lb = La, Rb = Ra;
        run (a, La, Ra, pa); run (b, Lb, Rb, pb);
        double err = 0; for (int i = 0; i < N; ++i) err = std::max (err, (double) std::abs (La[(size_t) i] - Lb[(size_t) i]));
        CHECK (err < 1e-6, "LFO amount 0 aimed at %s leaves the sound untouched (max diff %.2g)", target == 0 ? "SPEED" : (target == 1 ? "PITCH" : "DEPTH"), err);
    }

    // 9. LFO at full amount and top rate on every target stays finite and bounded
    for (int target = 0; target < 3; ++target)
        for (float knob : { 0.f, 0.5f, 1.f })
        {
            sc::Engine e; e.prepare (fs); sc::Params p; p.depth = 1.f; p.lfoTargets = 1 << target; p.lfoHz = sc::kMaxLfoHz; p.lfoAmount = 1.f;
            p.speedHz = sc::kMinSpeedHz + knob * (sc::kMaxSpeedHz - sc::kMinSpeedHz); p.pitch = knob * sc::kMaxPitch;
            auto L = makeSine(), R = makeSine();
            run (e, L, R, p);
            bool ok = true; for (int i = 0; i < N; ++i) if (! std::isfinite (L[(size_t) i]) || ! std::isfinite (R[(size_t) i]) || std::abs (L[(size_t) i]) > 2.f) ok = false;
            CHECK (ok, "LFO %s, 10 Hz, full amount, knob at %.0f %%: finite and within +/-2", target == 0 ? "SPEED" : (target == 1 ? "PITCH" : "DEPTH"), knob * 100.f);
        }

    // 9b. several switched on at once, and none switched on
    {
        sc::Engine e; e.prepare (fs); sc::Params p; p.depth = 1.f; p.lfoTargets = sc::lfoSpeed | sc::lfoPitch | sc::lfoDepth; p.lfoHz = 6.f; p.lfoAmount = 1.f;
        auto L = makeSine(), R = makeSine();
        run (e, L, R, p);
        bool ok = true; for (int i = 0; i < N; ++i) if (! std::isfinite (L[(size_t) i]) || std::abs (L[(size_t) i]) > 2.f) ok = false;
        CHECK (ok, "LFO on SPEED + PITCH + DEPTH together: finite and within +/-2");

        sc::Engine a, b; a.prepare (fs); b.prepare (fs); sc::Params pa, pb; pa.depth = pb.depth = 1.f;
        pb.lfoTargets = 0; pb.lfoHz = 5.f; pb.lfoAmount = 1.f;     // full amount but switched off for every knob
        auto La = makeSine(), Ra = makeSine(), Lb = La, Rb = Ra;
        run (a, La, Ra, pa); run (b, Lb, Rb, pb);
        double err = 0; for (int i = 0; i < N; ++i) err = std::max (err, (double) std::abs (La[(size_t) i] - Lb[(size_t) i]));
        CHECK (err < 1e-6, "LFO at full amount but switched off for all three: sound untouched (max diff %.2g)", err);

        // depth only vs depth + pitch must differ: the pitch switch really adds a second modulation
        sc::Engine c, d; c.prepare (fs); d.prepare (fs); sc::Params pc, pd; pc.depth = pd.depth = 1.f; pc.lfoHz = pd.lfoHz = 3.f; pc.lfoAmount = pd.lfoAmount = 1.f;
        pc.lfoTargets = sc::lfoDepth; pd.lfoTargets = sc::lfoDepth | sc::lfoPitch;
        auto Lc = makeSine(), Rc = makeSine(), Ld = Lc, Rd = Rc;
        run (c, Lc, Rc, pc); run (d, Ld, Rd, pd);
        double diff = 0; for (int i = 0; i < N; ++i) diff = std::max (diff, (double) std::abs (Lc[(size_t) i] - Ld[(size_t) i]));
        CHECK (diff > 0.05, "adding PITCH to a DEPTH-only LFO changes the sound (max difference %.3f)", diff);
    }

    // 10. bypass still passes the input untouched with the LFO running on depth
    {
        sc::Engine e; e.prepare (fs); sc::Params p; p.depth = 1.f; p.bypass = true; p.lfoTargets = sc::lfoDepth; p.lfoHz = 3.f; p.lfoAmount = 1.f;
        auto L = makeSine(), R = makeSine(); const auto in = L;
        run (e, L, R, p);
        double err = 0; for (int i = 0; i < N; ++i) err = std::max (err, (double) std::abs (L[(size_t) i] - in[(size_t) i]));
        CHECK (err < 1e-6, "bypass is clean with the LFO on depth (max diff %.2g)", err);
    }

    // 11. mono track: the one output carries both copies, which is the average of what the stereo outputs would be
    {
        sc::Engine st, mo; st.prepare (fs); mo.prepare (fs); sc::Params p; p.depth = 0.8f; p.pitch = 0.2f;
        auto L = makeSine(), R = makeSine(); const auto in = L;
        auto Lm = makeSine(), Rm = makeSine(); sc::Params pm = p; pm.monoSum = true;
        run (st, L, R, p); run (mo, Lm, Rm, pm);
        double err = 0, diffFromLeftOnly = 0;
        for (int i = 0; i < N; ++i)
        {
            err = std::max (err, (double) std::abs (Lm[(size_t) i] - 0.5f * (L[(size_t) i] + R[(size_t) i])));
            diffFromLeftOnly = std::max (diffFromLeftOnly, (double) std::abs (Lm[(size_t) i] - L[(size_t) i]));
        }
        CHECK (err < 1e-5, "mono output = both copies mixed (max diff %.2g)", err);
        CHECK (diffFromLeftOnly > 0.05, "mono output is not just the left copy (max difference %.3f)", diffFromLeftOnly);
        (void) in;
    }

    std::printf (fails ? "\n%d test(s) FAILED\n" : "\nall tests passed\n", fails);
    return fails ? 1 : 0;
}
