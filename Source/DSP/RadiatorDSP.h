/*
  ==============================================================================
   RADIATOR - Ring Modulator / Frequency Shifter
   DSP core (framework independent, header only, real-time safe after prepare)
  ==============================================================================
*/
#pragma once

#include <cmath>
#include <vector>
#include <array>
#include <random>
#include <algorithm>
#include <cstdint>

namespace rad
{
constexpr double kPi    = 3.14159265358979323846;
constexpr double kTwoPi = 6.28318530717958647692;

inline double midiToHz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }
inline double hzToMidi (double hz)   { return 69.0 + 12.0 * std::log2 (std::max (hz, 1.0e-6) / 440.0); }

//==============================================================================
/** 90-degree phase difference network (Olli Niemitalo's 8th order IIR allpass
    Hilbert pair). Zero latency, works relative to the sample rate. */
struct Hilbert
{
    static constexpr double ca[4] = { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 };
    static constexpr double cb[4] = { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 };

    double xa1[4] {}, xa2[4] {}, ya1[4] {}, ya2[4] {};
    double xb1[4] {}, xb2[4] {}, yb1[4] {}, yb2[4] {};
    double aDelay = 0.0;

    void reset()
    {
        for (int k = 0; k < 4; ++k)
            xa1[k] = xa2[k] = ya1[k] = ya2[k] = xb1[k] = xb2[k] = yb1[k] = yb2[k] = 0.0;
        aDelay = 0.0;
    }

    inline void process (double in, double& re, double& im) noexcept
    {
        double a = in, b = in;
        for (int k = 0; k < 4; ++k)
        {
            const double c = ca[k] * ca[k];
            const double y = c * (a + ya2[k]) - xa2[k];
            xa2[k] = xa1[k]; xa1[k] = a; ya2[k] = ya1[k]; ya1[k] = y; a = y;
        }
        for (int k = 0; k < 4; ++k)
        {
            const double c = cb[k] * cb[k];
            const double y = c * (b + yb2[k]) - xb2[k];
            xb2[k] = xb1[k]; xb1[k] = b; yb2[k] = yb1[k]; yb1[k] = y; b = y;
        }
        re = aDelay;      // path A delayed by one sample -> exact 90 deg (+-0.7 deg, 20 Hz..20 kHz @48k)
        im = b;
        aDelay = a;
    }
};

//==============================================================================
/** Per-base-sample control data computed by the processor, consumed by the
    (possibly oversampled) shift engine. */
struct ControlBlock
{
    std::vector<float> hzA, hzB;      // carrier frequency of voice A / B (Hz)
    std::vector<float> gA, gB;        // voice gains (B used only for X-Mod crossfade)
    std::vector<float> gUp, gLo;      // sideband gains (already normalised)
    std::vector<float> fb;            // feedback amount 0..0.95
    std::vector<float> fbDelayMs;     // feedback delay (ms)
    std::vector<float> stereoPhase;   // carrier phase offset for right channel (cycles 0..0.5)

    void resize (int n)
    {
        for (auto* v : { &hzA, &hzB, &gA, &gB, &gUp, &gLo, &fb, &fbDelayMs, &stereoPhase })
            v->assign ((size_t) std::max (n, 1), 0.0f);
    }
};

//==============================================================================
/** The heart of RADIATOR: eight-quadrant style multiplier.
    upper = I*cos + Q*sin    (sum frequencies / shift up)
    lower = I*cos - Q*sin    (difference frequencies / shift down)
    ring  = (upper + lower)/2 = I*cos                                      */
class ShiftEngine
{
public:
    void prepare (double baseRate, int maxChannels, double maxFbDelayMs = 260.0)
    {
        fsBase = baseRate;
        chans.resize ((size_t) std::max (1, maxChannels));
        const int maxLen = (int) std::ceil (baseRate * 4.0 * maxFbDelayMs * 0.001) + 8; // up to 4x OS
        for (auto& c : chans)
        {
            c.fbBuf.assign ((size_t) maxLen, 0.0f);
            c.w = 0;
        }
        reset();
    }

    void reset()
    {
        for (auto& c : chans)
        {
            c.hil.reset();
            std::fill (c.fbBuf.begin(), c.fbBuf.end(), 0.0f);
            c.w = 0; c.dcX = c.dcY = 0.0; c.fbDcX = c.fbDcY = 0.0;
        }
        phaseA = phaseB = 0.0;
    }

    /** 0 = lower 2x, 1 = off, 2 = upper 2x. A change cross-fades old and new
        sideband ratios over ~20 ms, so the jump in carrier phase never clicks. */
    void setShift2x (int mode) noexcept
    {
        if (mode == shift2x) return;
        prevShift2x = shift2x;
        shift2x = mode;
        xfade = 0.0;
    }
    void setPhases (double a, double b) noexcept { phaseA = a; phaseB = b; }
    double getPhaseA() const noexcept { return phaseA; }

    /** data: channel pointers of an oversampled block (numBase*os samples). */
    void process (float* const* data, int numCh, int numBase, int os, const ControlBlock& cb) noexcept
    {
        const double fs   = fsBase * os;
        const double invFs = 1.0 / fs;
        const double mU = (shift2x == 2 ? 2.0 : 1.0);
        const double mL = (shift2x == 0 ? 2.0 : 1.0);
        const bool sameRatio = (shift2x == 1);
        const double mUo = (prevShift2x == 2 ? 2.0 : 1.0);
        const double mLo = (prevShift2x == 0 ? 2.0 : 1.0);
        const bool sameRatioO = (prevShift2x == 1);
        const double xfadeInc = 1.0 / (0.02 * fs);
        const double dcCoef  = 1.0 - (kTwoPi * 6.0 / fs);   // wet DC blocker ~6 Hz
        const double fbDcCoef = 1.0 - (kTwoPi * 20.0 / fs); // feedback DC blocker ~20 Hz
        numCh = std::min (numCh, (int) chans.size());

        int n = 0;
        for (int i = 0; i < numBase; ++i)
        {
            const double incA = std::min ((double) cb.hzA[(size_t) i], 0.49 * fs) * invFs;
            const double incB = std::min ((double) cb.hzB[(size_t) i], 0.49 * fs) * invFs;
            const double gA = cb.gA[(size_t) i], gB = cb.gB[(size_t) i];
            const double gU = cb.gUp[(size_t) i], gL = cb.gLo[(size_t) i];
            const double fbAmt = cb.fb[(size_t) i];
            const double stereo = cb.stereoPhase[(size_t) i];
            const double dSamps = std::max (1.0, (double) cb.fbDelayMs[(size_t) i] * 0.001 * fs);

            for (int s = 0; s < os; ++s, ++n)
            {
                for (int ch = 0; ch < numCh; ++ch)
                {
                    auto& c = chans[(size_t) ch];
                    const int len = (int) c.fbBuf.size();

                    // ---- read feedback (fractional delay, linear interp)
                    double rp = (double) c.w - dSamps;
                    while (rp < 0.0) rp += len;
                    int r0 = (int) rp;
                    if (r0 >= len) { r0 -= len; rp -= len; }   // rp can round up to exactly len
                    const int r1 = (r0 + 1) % len;
                    const double fr = rp - r0;
                    const double fbSig = c.fbBuf[(size_t) r0] + fr * (c.fbBuf[(size_t) r1] - c.fbBuf[(size_t) r0]);

                    const double x = (double) data[ch][n] + fbAmt * fbSig;

                    double re, im;
                    c.hil.process (x, re, im);

                    const double chOff = (ch == 1 ? stereo : 0.0);
                    double wet = 0.0;
                    if (gA > 1.0e-6)
                        wet += gA * voice (re, im, phaseA + chOff, mU, mL, sameRatio, gU, gL);
                    if (gB > 1.0e-6)
                        wet += gB * voice (re, im, phaseB + chOff, mU, mL, sameRatio, gU, gL);
                    if (xfade < 1.0)
                    {
                        double old = 0.0;
                        if (gA > 1.0e-6) old += gA * voice (re, im, phaseA + chOff, mUo, mLo, sameRatioO, gU, gL);
                        if (gB > 1.0e-6) old += gB * voice (re, im, phaseB + chOff, mUo, mLo, sameRatioO, gU, gL);
                        wet = old + xfade * (wet - old);
                    }

                    // ---- DC block wet
                    const double y = wet - c.dcX + dcCoef * c.dcY;
                    c.dcX = wet; c.dcY = y;

                    // ---- feedback write: DC block + soft saturation keeps it stable
                    const double fy = y - c.fbDcX + fbDcCoef * c.fbDcY;
                    c.fbDcX = y; c.fbDcY = fy;
                    c.fbBuf[(size_t) c.w] = (float) std::tanh (fy);
                    c.w = (c.w + 1) % len;

                    data[ch][n] = (float) y;
                }

                if (xfade < 1.0) xfade = std::min (1.0, xfade + xfadeInc);
                phaseA += incA; phaseA -= std::floor (phaseA);
                phaseB += incB; phaseB -= std::floor (phaseB);
            }
        }

        // flush denormals in filter states
        for (auto& c : chans)
        {
            if (std::abs (c.dcY) < 1.0e-20) c.dcY = 0.0;
            if (std::abs (c.fbDcY) < 1.0e-20) c.fbDcY = 0.0;
        }
    }

private:
    static inline double voice (double re, double im, double ph, double mU, double mL, bool sameRatio, double gU, double gL) noexcept
    {
        const double tU = kTwoPi * ph * mU;
        const double tL = kTwoPi * ph * mL;
        const double up = re * std::cos (tU) + im * std::sin (tU);
        const double lo = sameRatio ? (re * std::cos (tU) - im * std::sin (tU))
                                     : (re * std::cos (tL) - im * std::sin (tL));
        return gU * up + gL * lo;
    }

    struct Chan
    {
        Hilbert hil;
        std::vector<float> fbBuf;
        int w = 0;
        double dcX = 0, dcY = 0, fbDcX = 0, fbDcY = 0;
    };

    std::vector<Chan> chans;
    double fsBase = 48000.0;
    double phaseA = 0.0, phaseB = 0.0;
    int shift2x = 1, prevShift2x = 1;
    double xfade = 1.0;
};

//==============================================================================
/** Peak envelope follower with dB mapping to 0..1 */
struct EnvFollower
{
    double env = 0.0, att = 0.0, rel = 0.0;
    void prepare (double fs, double attMs = 2.0, double relMs = 160.0)
    {
        att = std::exp (-1.0 / (fs * attMs * 0.001));
        rel = std::exp (-1.0 / (fs * relMs * 0.001));
        env = 0.0;
    }
    inline double process (double x) noexcept
    {
        const double a = std::abs (x);
        env = (a > env) ? a + att * (env - a) : a + rel * (env - a);
        return env;
    }
    /** 0..1 over a 48 dB window; sens 0..1 moves the window */
    inline double normalised (double sens) const noexcept
    {
        const double db = 20.0 * std::log10 (env + 1.0e-9) + (sens - 0.5) * 36.0;
        return std::clamp ((db + 54.0) / 48.0, 0.0, 1.0);
    }
};

//==============================================================================
/** Modulation engine: LFO waves, step sequencer, X-Mod glissando, envelope,
    envelope-triggered one-shot modes.                                           */
class ModEngine
{
public:
    enum Wave { Triangle = 0, Square, Random, SmartRandom, Step, XModUp, XModDown, Envelope, NumWaves };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        phase = 0.0; ramp = 0.0; smooth = 0.0; heldRandom = 0.0; target = 0.0;
        stepIndex = 0; oneShotDone = true; armed = true;
        slewFast = 1.0 - std::exp (-1.0 / (fs * 0.003));
    }

    void reset() { phase = 0.0; ramp = 0.0; stepIndex = 0; oneShotDone = true; }

    struct Out { double m = 0.0; double rampA = 0.0; bool xmod = false; bool unipolarEnv = false; };

    /** rateHz: cycles per second. lockedPhase >= 0 forces phase (host sync). */
    inline Out tick (int wave, double rateHz, bool envTrig, double envNorm,
                     const std::array<float, 8>& steps, int numSteps, double lockedPhase) noexcept
    {
        Out o;
        const double inc = rateHz / fs;

        // ----- envelope trigger detection (with hysteresis)
        bool trig = false;
        if (envTrig)
        {
            if (armed && envNorm > 0.42) { trig = true; armed = false; }
            else if (! armed && envNorm < 0.22) armed = true;
        }

        if (trig)
            onTrigger (wave, steps, numSteps);

        double prevPhase = phase;
        if (lockedPhase >= 0.0 && ! envTrig)
            phase = lockedPhase;
        else
            phase += inc;

        bool wrapped = false;
        if (phase >= 1.0)
        {
            wrapped = true;
            phase -= std::floor (phase);
            if (envTrig) oneShotDone = true;
        }
        if (lockedPhase >= 0.0 && ! envTrig && phase < prevPhase - 0.5)
            wrapped = true;

        const bool running = ! envTrig || ! oneShotDone;

        switch (wave)
        {
            case Triangle:
                if (envTrig) target = running ? (2.0 * phase - 1.0) : 1.0;            // one-shot ramp
                else         target = (phase < 0.5) ? (4.0 * phase - 1.0) : (3.0 - 4.0 * phase);
                smooth = target;
                break;

            case Square:
                if (envTrig) target = running ? 1.0 : 0.0;                              // pulse
                else         target = (phase < 0.5) ? 1.0 : -1.0;
                smooth += slewFast * (target - smooth);
                break;

            case Random:
                if (wrapped && ! envTrig) heldRandom = uni (rng) * 2.0 - 1.0;
                target = heldRandom;
                smooth += slewFast * (target - smooth);
                break;

            case SmartRandom:
            {
                if (wrapped && ! envTrig) heldRandom = musicalRandom();
                target = heldRandom;
                // glide over ~12% of a cycle: "intelligent" portamento
                const double glideSec = std::clamp (0.12 / std::max (rateHz, 0.01), 0.004, 0.4);
                const double k = 1.0 - std::exp (-1.0 / (fs * glideSec));
                smooth += k * (target - smooth);
                break;
            }

            case Step:
            {
                const int ns = std::clamp (numSteps, 1, 8);
                if (! envTrig)
                    stepIndex = std::min ((int) (phase * ns), ns - 1);
                target = steps[(size_t) std::clamp (stepIndex, 0, 7)];
                smooth += slewFast * (target - smooth);
                break;
            }

            case XModUp:
            case XModDown:
                ramp = phase;
                o.xmod = true;
                o.rampA = ramp;
                smooth = 0.0;
                break;

            case Envelope:
                o.unipolarEnv = true;
                smooth = envNorm;
                break;

            default: break;
        }

        o.m = smooth;
        return o;
    }

    int getStepIndex() const noexcept { return stepIndex; }
    double getPhase() const noexcept  { return phase; }

private:
    void onTrigger (int wave, const std::array<float, 8>&, int numSteps)
    {
        phase = 0.0;
        oneShotDone = false;
        switch (wave)
        {
            case Random:      heldRandom = uni (rng) * 2.0 - 1.0; break;
            case SmartRandom: heldRandom = musicalRandom(); break;
            case Step:        stepIndex = (stepIndex + 1) % std::clamp (numSteps, 1, 8); break;
            default: break;
        }
    }

    /** picks a musically useful interval; with depth 100% (= +-24 semitones) the
        carrier lands exactly on these intervals */
    double musicalRandom()
    {
        static constexpr int iv[] = { 0, 3, 4, 5, 7, 9, 12, -5, -7, -12, 7, 12, 19, 24, -24, 10 };
        const int idx = (int) (uni (rng) * 15.999);
        return iv[idx] / 24.0;
    }

    double fs = 48000.0, phase = 0.0, ramp = 0.0, smooth = 0.0, heldRandom = 0.0, target = 0.0;
    double slewFast = 0.01;
    int stepIndex = 0;
    bool oneShotDone = true, armed = true;
    std::mt19937 rng { 0x5EED };
    std::uniform_real_distribution<double> uni { 0.0, 1.0 };
};

//==============================================================================
/** Biquad (RBJ lowpass) used for the pitch detector decimation filter */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void lowpass (double fs, double fc, double q)
    {
        const double w = kTwoPi * fc / fs, cw = std::cos (w), sw = std::sin (w);
        const double al = sw / (2.0 * q), a0 = 1.0 + al;
        b0 = (1.0 - cw) * 0.5 / a0; b1 = (1.0 - cw) / a0; b2 = b0;
        a1 = -2.0 * cw / a0; a2 = (1.0 - al) / a0; z1 = z2 = 0.0;
    }
    inline double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

//==============================================================================
/** Monophonic pitch detector (YIN on a decimated signal). Runs inside the audio
    thread with a fixed, small CPU cost. It does NOT add latency to the audio
    path - only the tracking itself has ~25-45 ms of analysis time.          */
class PitchDetector
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        decim = std::max (1, (int) std::round (fs / 11025.0));
        dfs = fs / decim;
        lp1.lowpass (fs, dfs * 0.42, 0.5412);
        lp2.lowpass (fs, dfs * 0.42, 1.3066);
        winSize = 512;
        tauMax = std::min ((int) (dfs / 55.0), 400);   // lowest ~55 Hz (A1)
        tauMin = std::max (2, (int) (dfs / 1600.0));
        buf.assign ((size_t) (winSize + tauMax + 4), 0.0f);
        lin.assign (buf.size(), 0.0f);
        diff.assign ((size_t) tauMax + 2, 0.0f);
        writePos = 0; decimCount = 0; hopCount = 0; filled = 0;
        freq = 0.0; lastGood = 0.0; confidence = 0.0;
        hist.fill (0.0);
    }

    /** push one input sample; returns true when a new estimate is available */
    inline bool push (double x) noexcept
    {
        const double f = lp2.process (lp1.process (x));
        if (++decimCount < decim) return false;
        decimCount = 0;

        // shift-free ring buffer: store linearly, copy when analysing
        buf[(size_t) writePos] = (float) f;
        writePos = (writePos + 1) % (int) buf.size();
        if (filled < (int) buf.size()) ++filled;

        if (++hopCount < hop) return false;
        hopCount = 0;
        if (filled < (int) buf.size()) return false;
        if (enabled) analyse();
        return enabled;
    }

    void setEnabled (bool e) noexcept { enabled = e; }
    double getFrequency() const noexcept { return freq; }      // 0 = unvoiced
    double getLastGood() const noexcept  { return lastGood; }  // held value
    double getConfidence() const noexcept { return confidence; }

private:
    void analyse() noexcept
    {
        const int N = (int) buf.size();
        // unwrap into linear order (oldest first), scratch is sized in prepare()
        for (int i = 0; i < N; ++i)
            lin[(size_t) i] = buf[(size_t) ((writePos + i) % N)];

        // energy gate
        double e = 0.0;
        for (int j = 0; j < winSize; ++j) e += (double) lin[(size_t) j] * lin[(size_t) j];
        const double rms = std::sqrt (e / winSize);
        if (rms < 0.0025) { freq = 0.0; confidence = 0.0; return; }   // ~ -52 dBFS

        // YIN difference + cumulative mean normalised difference
        diff[0] = 1.0f;
        double running = 0.0;
        int found = -1;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double d = 0.0;
            const float* a = lin.data();
            const float* b = lin.data() + tau;
            for (int j = 0; j < winSize; ++j)
            {
                const double t = (double) a[j] - b[j];
                d += t * t;
            }
            running += d;
            diff[(size_t) tau] = (float) (running > 0.0 ? d * tau / running : 1.0);
        }
        for (int tau = tauMin; tau < tauMax; ++tau)
        {
            if (diff[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < tauMax && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
                found = tau;
                break;
            }
        }
        if (found < 0) { freq = 0.0; confidence = 0.0; return; }

        // parabolic interpolation
        double betterTau = found;
        if (found > 1 && found < tauMax)
        {
            const double s0 = diff[(size_t) found - 1], s1 = diff[(size_t) found], s2 = diff[(size_t) found + 1];
            const double den = 2.0 * (2.0 * s1 - s2 - s0);
            if (std::abs (den) > 1.0e-12) betterTau = found + (s2 - s0) / den;
        }
        const double f = dfs / betterTau;
        confidence = 1.0 - diff[(size_t) found];

        // median of 3 to kill octave blips
        hist[2] = hist[1]; hist[1] = hist[0]; hist[0] = f;
        double a = hist[0], b = hist[1], c = hist[2];
        double med = std::max (std::min (a, b), std::min (std::max (a, b), c));
        if (med <= 0.0) med = f;
        freq = med;
        lastGood = med;
    }

    double fs = 48000.0, dfs = 12000.0;
    int decim = 4, winSize = 512, tauMax = 200, tauMin = 4, hop = 96;
    int writePos = 0, decimCount = 0, hopCount = 0, filled = 0;
    bool enabled = true;
    Biquad lp1, lp2;
    std::vector<float> buf, lin, diff;
    std::array<double, 3> hist {};
    double freq = 0.0, lastGood = 0.0, confidence = 0.0;
};

} // namespace rad
