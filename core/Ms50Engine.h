// Circuit-level model of the MS-50 patchable synthesizer (boards KLM-164B and KLM-165B).
// Plain C++17, no framework. Every module works in volts; cables join jacks into nets that are solved
// from the output and input resistances of the circuit. Part references (R44, C26...) are from the
// service schematics in sources/; docs/QUALITY.md lists what is read, computed and estimated.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ms50
{

// ---- Jacks -------------------------------------------------------------------------------------
enum Jack : int
{
    // VCO
    jVcoHzV, jVcoOctV, jVcoFreqA, jVcoFreqB, jVcoPwm, jVcoTri, jVcoSaw, jVcoPulse,
    // VCF
    jVcfIn, jVcfFcm, jVcfOut,
    // VCA
    jVcaIn, jVcaCv, jVcaOut,
    // EG-1 (ADSR)
    jEg1Trig, jEg1Out1, jEg1Out2, jEg1Out3,
    // EG-2 (HDAR)
    jEg2Trig, jEg2Out1, jEg2Out2, jEg2DelayTrig,
    // MG
    jMgFreq, jMgPwm, jMgTri, jMgSawDown, jMgSawUp, jMgPulse,
    // Adding amplifier
    jAddIn1, jAddIn2, jAddIn3, jAddOut,
    // Voltage supply, integrator, inverter
    jVsOut, jItgIn, jItgOut, jInvIn, jInvOut,
    // Modulation VCA, ring modulator
    jMvcaCv, jMvcaIn, jMvcaOut, jRmA, jRmB, jRmOut,
    // Voltmeter, trigger switch
    jVmAc, jVmDc, jTrigSwOut,
    // Sample and hold, noise, divider
    jShIn, jShClockIn, jShClockOut, jShOut, jNoisePink, jNoiseWhite, jDivIn, jDiv2, jDiv4,
    // Audio amplifier, headphone amplifier
    jAampIn, jAampOut, jAampTrig, jAampEnv, jHpIn,
    // Junctions: 3, 3, 6, 3, 3 jacks in parallel
    jJunction0,
    jJunctionLast = jJunction0 + 17,
    // Keyboard interface (not on the MS-50: the keyboard of the manual's charts, and the way out to the host)
    jKbdHzV, jKbdOctV, jKbdTrig, jKbdWheel, jExtOut, jAmpIn,
    // Side-chain right: a second voltage from the host, for a trigger (0.2.0)
    jExtTrig,
    // Second side-chain, left and right: two more voltages (0.3.0; an SQ-10's channels B and C)
    jExtB, jExtC,
    kNumJacks
};

struct JackInfo
{
    const char* id;      // stable name, used in presets and saved state
    bool output;
    float ohms;          // output: source resistance; input: load to ground
};

inline const JackInfo& jackInfo (int j)
{
    static const JackInfo info[kNumJacks] = {
        { "vco.hzv", false, 100e3f }, { "vco.octv", false, 110e3f }, { "vco.freqa", false, 100e3f }, { "vco.freqb", false, 100e3f },
        { "vco.pwm", false, 100e3f }, { "vco.tri", true, 1.3e3f }, { "vco.saw", true, 2.3e3f }, { "vco.pulse", true, 2.4e3f },
        { "vcf.in", false, 100e3f }, { "vcf.fcm", false, 100e3f }, { "vcf.out", true, 1e3f },
        { "vca.in", false, 100e3f }, { "vca.cv", false, 100e3f }, { "vca.out", true, 1e3f },
        { "eg1.trig", false, 220e3f }, { "eg1.out1", true, 1e3f }, { "eg1.out2", true, 1e3f }, { "eg1.out3", true, 1e3f },
        { "eg2.trig", false, 220e3f }, { "eg2.out1", true, 1e3f }, { "eg2.out2", true, 1e3f }, { "eg2.dtrig", true, 470.0f },
        { "mg.freq", false, 100e3f }, { "mg.pwm", false, 100e3f }, { "mg.tri", true, 1.1e3f }, { "mg.sawdn", true, 1.7e3f },
        { "mg.sawup", true, 1.7e3f }, { "mg.pulse", true, 1.7e3f },
        { "add.in1", false, 100e3f }, { "add.in2", false, 100e3f }, { "add.in3", false, 100e3f }, { "add.out", true, 100.0f },
        { "vs.out", true, 1e3f }, { "itg.in", false, 100e3f }, { "itg.out", true, 100.0f }, { "inv.in", false, 100e3f }, { "inv.out", true, 470.0f },
        { "mvca.cv", false, 10e3f }, { "mvca.in", false, 100e3f }, { "mvca.out", true, 470.0f },
        { "rm.a", false, 100e3f }, { "rm.b", false, 100e3f }, { "rm.out", true, 1.9e3f },
        { "vm.ac", false, 240e3f }, { "vm.dc", false, 240e3f }, { "trigsw.out", true, 470.0f },
        { "sh.in", false, 100e3f }, { "sh.clockin", false, 10e3f }, { "sh.clockout", true, 100.0f }, { "sh.out", true, 1e3f },
        { "ng.pink", true, 1e3f }, { "ng.white", true, 1e3f }, { "div.in", false, 94e3f }, { "div.2", true, 470.0f }, { "div.4", true, 470.0f },
        { "aamp.in", false, 4.7e3f }, { "aamp.out", true, 1.9e3f }, { "aamp.trig", true, 2.7e3f }, { "aamp.env", true, 1.35e3f }, { "hp.in", false, 100e3f },
        { "junc.1", false, 0 }, { "junc.2", false, 0 }, { "junc.3", false, 0 }, { "junc.4", false, 0 }, { "junc.5", false, 0 }, { "junc.6", false, 0 },
        { "junc.7", false, 0 }, { "junc.8", false, 0 }, { "junc.9", false, 0 }, { "junc.10", false, 0 }, { "junc.11", false, 0 }, { "junc.12", false, 0 },
        { "junc.13", false, 0 }, { "junc.14", false, 0 }, { "junc.15", false, 0 }, { "junc.16", false, 0 }, { "junc.17", false, 0 }, { "junc.18", false, 0 },
        { "kbd.hzv", true, 1.0f }, { "kbd.octv", true, 1.0f }, { "kbd.trig", true, 1.0f }, { "kbd.wheel", true, 1.0f },
        { "ext.out", true, 100.0f }, { "amp.in", false, 100e3f }, { "ext.trig", true, 100.0f }, { "ext.b", true, 100.0f }, { "ext.c", true, 100.0f },
    };
    return info[j];
}

inline bool isJunction (int j) { return j >= jJunction0 && j <= jJunctionLast; }
// Junction group of a junction jack: 3, 3, 6, 3, 3 ("3 x 4, 6 x 1" in the specifications).
inline int junctionGroup (int j)
{
    const int i = j - jJunction0;
    return i < 3 ? 0 : i < 6 ? 1 : i < 12 ? 2 : i < 15 ? 3 : 4;
}
inline int jackFromId (const char* id)
{
    for (int j = 0; j < kNumJacks; ++j)
    {
        const char* a = jackInfo (j).id; const char* b = id;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == 0 && *b == 0) return j;
    }
    return -1;
}

// ---- Knobs -------------------------------------------------------------------------------------
enum Knob : int
{
    kVcoPitch, kVcoPw, kVcoFmA, kVcoFmB,
    kVcfCutoff, kVcfPeak, kVcfFcm,
    kVcaLowCut, kVcaIntensity,
    kEg1Attack, kEg1Decay, kEg1Sustain, kEg1Release,
    kEg2Hold, kEg2Delay, kEg2Attack, kEg2Release,
    kMgFreq, kMgPw, kMgFm,
    kAddCh1, kAddCh2, kAddCh3,
    kVsVolts, kItgTime, kShClock, kAampLevel, kHpLevel,
    kNumKnobs
};

struct Cable { std::uint8_t a = 0, b = 0, colour = 0; };

constexpr int kMaxCables = 48;

struct Patch
{
    Cable cables[kMaxCables];
    int count = 0;

    bool plugged (int jack) const
    {
        for (int i = 0; i < count; ++i) if (cables[i].a == jack || cables[i].b == jack) return true;
        return false;
    }
    int cableAt (int jack) const
    {
        for (int i = 0; i < count; ++i) if (cables[i].a == jack || cables[i].b == jack) return i;
        return -1;
    }
    // One plug per jack, as on the unit. Returns false when either jack is taken or the patch is full.
    bool add (int a, int b, int colour = 0)
    {
        if (a == b || a < 0 || b < 0 || a >= kNumJacks || b >= kNumJacks || count >= kMaxCables || plugged (a) || plugged (b)) return false;
        cables[count++] = { (std::uint8_t) a, (std::uint8_t) b, (std::uint8_t) colour };
        return true;
    }
    void remove (int index)
    {
        if (index < 0 || index >= count) return;
        for (int i = index; i + 1 < count; ++i) cables[i] = cables[i + 1];
        --count;
    }
    void clear() { count = 0; }
    bool operator== (const Patch& o) const
    {
        if (count != o.count) return false;
        for (int i = 0; i < count; ++i)
            if (cables[i].a != o.cables[i].a || cables[i].b != o.cables[i].b || cables[i].colour != o.cables[i].colour) return false;
        return true;
    }
    bool operator!= (const Patch& o) const { return ! (*this == o); }
};

struct Params
{
    // Panel: every knob 0..1 (the panel's 0..10), as printed in the manual's setting charts.
    float knob[kNumKnobs] = {
        0.5f, 0.0f, 0.0f, 0.0f,      // VCO: pitch (centre), PW, FM A, FM B
        1.0f, 0.0f, 0.0f,            // VCF: cutoff, peak, FcM
        0.0f, 1.0f,                  // VCA: low cut, intensity
        0.0f, 0.5f, 0.5f, 0.2f,      // EG-1
        0.0f, 0.0f, 0.0f, 0.0f,      // EG-2
        0.5f, 0.5f, 0.0f,            // MG
        0.5f, 0.5f, 0.5f,            // adding amplifier
        0.5f, 0.0f, 0.5f, 0.5f, 0.5f // VS (0 V), integrator, S/H clock, audio amp, headphone amp
    };
    int scale = 2;                   // 0 = 32', 1 = 16', 2 = 8', 3 = 4'
    bool trigButton = false;         // TRIG SWITCH held down
    bool notesPressTrig = false;     // this program: a note from the keyboard also holds the TRIG SWITCH down

    // Keyboard interface and additions (not on the instrument)
    float pitchBend = 0.0f;          // -1..1
    float wheel = 0.0f;              // 0..1 -> 0..+5 V at the WHEEL jack
    float bendRange = 2.0f;          // semitones each way
    float drift = 1.0f / 3.0f;       // 0..1 -> VCO wander up to about 3 cents
    int priority = 0;                // 0 last note, 1 highest, 2 lowest
    bool retrigger = true;           // a new note while one is held opens the trigger for a moment
    float masterTune = 0.0f;         // cents
};

namespace detail
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kRail = 13.5;       // what a 4558 on +/-15 V can swing

inline double clampd (double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

// "A" (audio, log) taper: 10% of the track at half rotation. "C" is the same curve from the other end.
inline double taperA (double p)
{
    p = clampd (p, 0.0, 1.0);
    return (std::exp (p * 4.394449154672439) - 1.0) / 80.0;
}
inline double taperC (double p) { return 1.0 - taperA (1.0 - p); }

// Op-amp output running into the rails.
inline double railClip (double v, double lim = kRail)
{
    constexpr double knee = 0.6;
    const double a = std::fabs (v);
    if (a <= lim - knee) return v;
    if (a >= lim + knee) return v < 0 ? -lim : lim;
    const double d = a - (lim - knee);
    const double y = a - d * d / (4.0 * knee);
    return v < 0 ? -y : y;
}

inline double fastTanh (double x)
{
    if (x > 4.97) return 0.9999;
    if (x < -4.97) return -0.9999;
    const double x2 = x * x;
    return x * (135135.0 + x2 * (17325.0 + x2 * (378.0 + x2)))
             / (135135.0 + x2 * (62370.0 + x2 * (3150.0 + x2 * 28.0)));
}

struct Rng
{
    std::uint32_t s = 0x9E3779B9u;
    std::uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double uniform() { return (next() >> 8) * (1.0 / 16777216.0); }
    double bipolar() { return uniform() * 2.0 - 1.0; }
    double gaussish() { return (uniform() + uniform() + uniform() - 1.5) * 2.0; } // sd 1
};

inline double rcCoeff (double seconds, double fs) { return 1.0 - std::exp (-1.0 / (std::max (1e-7, seconds) * fs)); }
inline double hzCoeff (double hz, double fs) { return 1.0 - std::exp (-2.0 * kPi * hz / fs); }

// Kaiser-windowed sinc decimator.
class Decimator
{
public:
    void prepare (int factor)
    {
        const int n = 32 * factor;
        taps.assign ((size_t) n, 0.0);
        const double fc = 0.46 / factor, beta = 8.0;
        double sum = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double m = i - (n - 1) * 0.5;
            const double sinc = (std::fabs (m) < 1e-9) ? 2.0 * fc : std::sin (2.0 * kPi * fc * m) / (kPi * m);
            const double r = 2.0 * i / (n - 1) - 1.0;
            const double w = bessel0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / bessel0 (beta);
            taps[(size_t) i] = sinc * w;
            sum += taps[(size_t) i];
        }
        for (auto& t : taps) t /= sum;
        buf.assign ((size_t) n * 2, 0.0);
        pos = 0;
    }
    void push (double x)
    {
        const size_t n = taps.size();
        buf[pos] = x; buf[pos + n] = x;
        pos = (pos + 1) % n;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0); pos = 0; }
    double read() const
    {
        const size_t n = taps.size();
        const double* b = buf.data() + pos;
        double acc = 0.0;
        for (size_t i = 0; i < n; ++i) acc += b[i] * taps[i];
        return acc;
    }
private:
    static double bessel0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 30; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
        return sum;
    }
    std::vector<double> taps, buf;
    size_t pos = 0;
};

// Band-limited step from the integrated cubic B-spline: four samples, two of them ahead of the step,
// so the corrected signal comes out two samples late. Images near the sample rate are down by sinc^4.
struct Blep4
{
    double c[4] = { 0, 0, 0, 0 };   // corrections for samples n-2, n-1, n, n+1
    double z1 = 0.0, z2 = 0.0;      // the uncorrected signal, one and two samples back

    void add (double h, double x)   // x: fraction of a sample since the step, 0..1
    {
        const double t = x - 1.0, x2 = x * x, t2 = t * t, u = 1.0 - x;
        c[0] += h * x2 * x2 / 24.0;
        c[1] += h * (0.5 + 2.0 * t / 3.0 - t2 * t / 3.0 - t2 * t2 / 8.0);
        c[2] += h * (-0.5 + 2.0 * x / 3.0 - x2 * x / 3.0 + x2 * x2 / 8.0);
        c[3] -= h * u * u * u * u / 24.0;
    }
    double next (double naive)      // the signal of two samples ago, corrected
    {
        const double y = z2 + c[0];
        z2 = z1; z1 = naive;
        c[0] = c[1]; c[1] = c[2]; c[2] = c[3]; c[3] = 0.0;
        return y;
    }
    void reset() { c[0] = c[1] = c[2] = c[3] = 0.0; z1 = z2 = 0.0; }
};
} // namespace detail

// ---- VCF: Sallen-Key low-pass on a CA3019 diode bridge (KOD-A40045) --------------------------------
// The bridge is two resistors in series, set by the current the control op-amp pushes through it. Their
// midpoints go through C11 and C12 (2 x 0.022 uF) to the feedback, the output node through C13 (0.022 uF)
// to ground. IC4 has a gain of 123 (R44 220k / R45 1.8k) until its eight feedback diodes conduct.
struct DiodeBridgeFilter
{
    static constexpr double kInput = 47.0 / (4300.0 + 47.0);   // R53 / R51 ahead of the bridge
    static constexpr double kAmp = 1.0 + 220.0 / 1.8;          // IC4 small-signal gain
    static constexpr double kVs = 0.094;                       // 2 * n * Vt of a diode pair (n = 1.8)
    static constexpr int kTable = 2048;
    static constexpr double kTableMax = 40.0;                  // volts the amplifier would reach without its diodes

    double v2 = 0.0, w = 0.0, s1p = 0.0, s2p = 0.0, y = 0.0;
    std::vector<double> limiter;                               // amplifier output for the ideal output 0..kTableMax

    void prepare()
    {
        // Output y with R44 and two strings of four diodes in the feedback:
        //   ideal = y + R44 * 2 * Is * sinh (y / (4 n Vt)), solved for y on a grid.
        limiter.assign ((size_t) kTable + 2, 0.0);
        const double R = 220e3, Is = 2.5e-9, vd = 4.0 * 1.8 * 0.02585;
        double yy = 0.0;
        for (int i = 0; i <= kTable + 1; ++i)
        {
            const double x = kTableMax * i / kTable;
            for (int it = 0; it < 30; ++it)
            {
                const double f = yy + R * 2.0 * Is * std::sinh (yy / vd) - x;
                const double d = 1.0 + R * 2.0 * Is * std::cosh (yy / vd) / vd;
                yy -= f / d;
            }
            limiter[(size_t) i] = yy;
        }
    }
    void reset() { v2 = w = s1p = s2p = y = 0.0; }

    double limit (double x, double& slope) const
    {
        const double a = std::min (std::fabs (x), kTableMax * 0.999) * (kTable / kTableMax);
        const int i = (int) a;
        const double f = a - i, y0 = limiter[(size_t) i], y1 = limiter[(size_t) i + 1];
        slope = (y1 - y0) * (kTable / kTableMax);
        const double v = y0 + (y1 - y0) * f;
        return x < 0 ? -v : v;
    }

    // in: volts at SIG IN. a: bridge conductance over C13 (1/s), prewarped. beta: feedback fraction (PEAK).
    // h: half the sample period. Returns the amplifier output (volts, before the output stage).
    double process (double in, double a, double beta, double h)
    {
        using detail::fastTanh;
        const double x = in * kInput;
        double vm = w + beta * y, n2 = v2;
        for (int it = 0; it < 4; ++it)
        {
            const double t1 = fastTanh ((x - vm) / kVs), t2 = fastTanh ((vm - n2) / kVs);
            const double d1 = 1.0 - t1 * t1, d2 = 1.0 - t2 * t2;
            double slope;
            const double yy = limit (kAmp * n2, slope);
            const double s2 = a * kVs * t2;
            const double s1 = 0.5 * a * kVs * (t1 - t2);
            const double F1 = n2 - v2 - h * (s2 + s2p);
            const double F2 = (vm - beta * yy) - w - h * (s1 + s1p);
            const double J11 = 1.0 + h * a * d2, J12 = -h * a * d2;
            const double J21 = -beta * kAmp * slope - h * 0.5 * a * d2, J22 = 1.0 + h * 0.5 * a * (d1 + d2);
            const double det = J11 * J22 - J12 * J21;
            const double dn = (-F1 * J22 + F2 * J12) / det;
            const double dm = (-F2 * J11 + F1 * J21) / det;
            n2 += dn; vm += dm;
            if (std::fabs (dn) + std::fabs (dm) < 1e-10) break;
        }
        const double t1 = fastTanh ((x - vm) / kVs), t2 = fastTanh ((vm - n2) / kVs);
        double slope;
        y = limit (kAmp * n2, slope);
        s2p = a * kVs * t2;
        s1p = 0.5 * a * kVs * (t1 - t2);
        v2 = n2;
        w = vm - beta * y;
        return y;
    }
};

class Engine
{
public:
    // Volts at the AMP jack to digital full scale: a 3 Vp-p oscillator through the open VCA peaks near -9 dBFS.
    static constexpr double kVoltsToFullScale = 0.25;
    static constexpr double kHzPerVolt = 125.0;           // "8 mV gives 1 Hz, at 8' scale" (manual p. 16)
    static constexpr double kHzVNormal = 15.0 / 11.0;     // R43 10k / R41 1k on the Hz/V jack's switch contact
    static constexpr double kTrigHigh = 15.0 * 2.2 / 6.5; // trigger outputs at rest: 4.3k / 2.2k from +15 V
    static constexpr double kEgTop = 15.0 * 2.126 / (4.3 + 2.126); // EG-1 full level: R92 into VR18 || R95
    static constexpr double kVcfCentreHz = 1700.0;        // cutoff with the knob at 5 (estimated from the setting charts)
    static constexpr double kVcfKnobOctaves = 10.8;       // +/-15 V through R57 1M against FcM's R62 180k
    static constexpr double kPeakCalibration = 1.375;      // brings self-oscillation to PEAK = 8 (manual p. 19)
    static constexpr int kOctVZeroNote = 53;              // OCT/V output of the keyboard interface: 0 V at F3

    void prepare (double sampleRate)
    {
        using namespace detail;
        fs = sampleRate;
        os = sampleRate < 70000.0 ? 4 : (sampleRate < 140000.0 ? 2 : 1);
        fsOs = fs * os;
        dt = 1.0 / fsOs;
        decim.prepare (os);
        vcf.prepare();
        paramSmooth = rcCoeff (0.004, fs);
        triLp = hzCoeff (13500.0, fsOs);            // C8 0.01 uF on the triangle output
        vcaOutHp = hzCoeff (1.6, fsOs);             // C22 10 uF into a 10k load
        aampHp = hzCoeff (16.0, fsOs);              // C23 1 uF into R 10k
        efA1 = rcCoeff (0.022, fsOs);               // R117 2.2k, C25 10 uF
        efA2 = rcCoeff (0.010, fsOs);               // R107 10k, C26 1 uF
        pinkA = hzCoeff (32.9, fsOs);               // C9 0.022 uF across R29 220k
        mvcaUp = rcCoeff (0.004, fsOs);             // photocell: quick to light, slow to dark (estimated)
        mvcaDown = rcCoeff (0.060, fsOs);
        meterA = rcCoeff (0.25, fsOs);
        // White noise is generated at the oversampled rate and held to the audio band by a 22 kHz
        // two-pole filter, so that modules downstream see the same noise at every host rate.
        {
            const double w0 = 2.0 * kPi * std::min (22000.0, 0.4 * fsOs) / fsOs, q = 0.7071;
            const double alpha = std::sin (w0) / (2.0 * q), c = std::cos (w0), a0 = 1.0 + alpha;
            nb0 = (1.0 - c) * 0.5 / a0; nb1 = (1.0 - c) / a0; nb2 = nb0;
            na1 = -2.0 * c / a0; na2 = (1.0 - alpha) / a0;
            // gain for 0.5 V rms out of unit-variance input
            double z1 = 0, z2 = 0, energy = 0;
            for (int i = 0; i < 4096; ++i)
            {
                const double x = i == 0 ? 1.0 : 0.0;
                const double yv = nb0 * x + z1;
                z1 = nb1 * x - na1 * yv + z2; z2 = nb2 * x - na2 * yv;
                energy += yv * yv;
            }
            noiseAmp = 0.5 / std::sqrt (energy);
        }
        reset();
        rebuildNets();
    }

    void reset()
    {
        sm = target;
        decim.clear();
        vcf.reset();
        std::fill (std::begin (out), std::end (out), 0.0);
        std::fill (std::begin (in), std::end (in), 0.0);
        out[jEg1Out2] = -kEgTop; out[jEg1Out3] = kEgTop; out[jEg2Out2] = -5.0;
        out[jEg2DelayTrig] = out[jTrigSwOut] = out[jDiv2] = out[jDiv4] = out[jAampTrig] = out[jKbdTrig] = out[jExtTrig] = kTrigHigh;
        vcoPhase = 0.21; sawBlep.reset(); pulseBlep.reset(); vcoPulseHigh = true; triZ = 0.0; driftCents = 0.0;
        vcaHpZ = vcaOutZ = 0.0;
        eg1 = 0.0; eg1Gate = false; eg1Attack = false;
        eg2 = 0.0; eg2Gate = false; eg2Hold = 0.0; eg2Delay = 0.0; eg2Held = false; eg2On = false;
        mgPhase = 0.0;
        itg = 0.0; mvcaG = 0.0;
        shValue = 0.0; shPhase = 0.0; shClockHigh = false; shInHigh = true;
        nz1 = nz2 = 0.0; pink = 0.0;
        divInHigh = true; div2On = false; div4On = false;
        aampZ = 0.0; ef1 = ef2 = 0.0; aampTrigOn = false;
        acPeakHi = acPeakLo = 0.0; meter = 0.0;
        heldCount = 0; kbdNote = 60; retrigSamples = 0; wheelZ = 0.0; bendZ = 0.0; kbdSemisSeen = -1.0; slowCount = 15;
        extPrev = 0.0; extTrigPrev = kTrigHigh; extBPrev = extCPrev = 0.0;
    }

    void setParams (const Params& p) { target = p; }
    const Params& getParams() const { return target; }

    void setPatch (const Patch& p) { patch = p; rebuildNets(); }
    const Patch& getPatch() const { return patch; }

    // ---- Keyboard interface
    void noteOn (int note, float /*velocity*/ = 1.0f)
    {
        note = std::clamp (note, 0, 127);
        for (int i = 0; i < heldCount; ++i) if (held[i] == note) { removeHeld (i); break; }
        if (heldCount < (int) held.size()) held[(size_t) heldCount++] = note;
        const int before = kbdNote; const bool was = heldCount > 1;
        pickNote();
        if (was && target.retrigger && kbdNote != before) retrigSamples = (int) (0.0015 * fsOs);
    }
    void noteOff (int note)
    {
        for (int i = 0; i < heldCount; ++i) if (held[i] == note) { removeHeld (i); break; }
        pickNote();
    }
    void allNotesOff() { heldCount = 0; }

    // ---- Probes (lamps, meter, tests)
    double jackVolts (int j) const { return jackInfo (j).output ? out[j] : in[j]; }
    double netVolts (int j) const { return in[j]; }             // what a plug in this jack sees
    bool lampEg1() const { return eg1Gate; }
    bool lampEg2() const { return eg2Gate; }
    bool lampMg() const { return mgPhase < 0.5; }
    bool lampClock() const { return shClockHigh; }
    bool lampPeak() const { return ef2 > 4.4; }
    bool lampTrig() const { return aampTrigOn; }
    double meterVolts() const { return meter; }
    double vcoHz() const { return lastVcoHz; }
    double vcfHz() const { return lastVcfHz; }
    double mgHz() const { return lastMgHz; }
    double clockHz() const { return lastClockHz; }
    int oversampling() const { return os; }

    // extIn may be null. out receives the AMP jack plus the headphone amplifier.
    void process (const float* extIn, float* output, int numSamples) { process (extIn, nullptr, output, numSamples); }
    void process (const float* extIn, const float* extTrig, float* output, int numSamples) { process (extIn, extTrig, nullptr, nullptr, output, numSamples); }

    // Host voltages, at 0.25 full scale per volt: extIn drives EXT IN (pitch or audio), extTrig drives
    // EXT TRIG, extB and extC the second side-chain's EXT B and EXT C. Without a signal EXT TRIG rests
    // high, so an S-trig input patched to it stays off; the others rest at 0 V.
    void process (const float* extIn, const float* extTrig, const float* extB, const float* extC, float* output, int numSamples)
    {
        using namespace detail;
        for (int n = 0; n < numSamples; ++n)
        {
            smoothParams();
            updateControlRate();
            const double extNow = extIn != nullptr ? (double) extIn[n] / kVoltsToFullScale : 0.0;
            const double trigNow = extTrig != nullptr ? (double) extTrig[n] / kVoltsToFullScale : kTrigHigh;
            const double bNow = extB != nullptr ? (double) extB[n] / kVoltsToFullScale : 0.0;
            const double cNow = extC != nullptr ? (double) extC[n] / kVoltsToFullScale : 0.0;
            double host = 0.0;
            for (int k = 0; k < os; ++k)
            {
                out[jExtOut] = extPrev + (extNow - extPrev) * (double) (k + 1) / os;
                out[jExtTrig] = extTrigPrev + (trigNow - extTrigPrev) * (double) (k + 1) / os;
                out[jExtB] = extBPrev + (bNow - extBPrev) * (double) (k + 1) / os;
                out[jExtC] = extCPrev + (cNow - extCPrev) * (double) (k + 1) / os;
                solveNets();
                tick();
                host = in[jAmpIn] + hpGain * in[jHpIn];
                if (os > 1) decim.push (host);
            }
            extPrev = extNow; extTrigPrev = trigNow; extBPrev = bNow; extCPrev = cNow;
            const double y = os > 1 ? decim.read() : host;
            output[n] = (float) (y * kVoltsToFullScale);
        }
        flushDenormals();
    }

private:
    // ---- Nets ----------------------------------------------------------------------------------
    struct Net { int firstOut, numOut, firstIn, numIn; double gIn; };

    void rebuildNets()
    {
        int parent[kNumJacks];
        for (int j = 0; j < kNumJacks; ++j) parent[j] = j;
        auto find = [&parent] (int j) { while (parent[j] != j) { parent[j] = parent[parent[j]]; j = parent[j]; } return j; };
        auto join = [&] (int a, int b) { parent[find (a)] = find (b); };
        for (int j = jJunction0 + 1; j <= jJunctionLast; ++j)
            if (junctionGroup (j) == junctionGroup (j - 1)) join (j, j - 1);
        for (int i = 0; i < patch.count; ++i) join (patch.cables[i].a, patch.cables[i].b);

        numNets = 0; numMembers = 0;
        for (int j = 0; j < kNumJacks; ++j) { plugged[j] = patch.plugged (j); netOf[j] = -1; }
        for (int root = 0; root < kNumJacks; ++root)
        {
            if (find (root) != root) continue;
            // only nets a plug is in
            bool any = false;
            for (int j = 0; j < kNumJacks; ++j) if (find (j) == root && plugged[j]) any = true;
            if (! any) continue;
            Net net { numMembers, 0, 0, 0, 0.0 };
            for (int j = 0; j < kNumJacks; ++j)
                if (find (j) == root && plugged[j] && jackInfo (j).output) { members[numMembers++] = j; ++net.numOut; }
            net.firstIn = numMembers;
            for (int j = 0; j < kNumJacks; ++j)
                if (find (j) == root && plugged[j] && ! jackInfo (j).output && ! isJunction (j))
                {
                    members[numMembers++] = j; ++net.numIn;
                    net.gIn += 1.0 / (double) jackInfo (j).ohms;
                }
            for (int j = 0; j < kNumJacks; ++j) if (find (j) == root) netOf[j] = numNets;
            nets[numNets++] = net;
        }
        for (int j = 0; j < kNumJacks; ++j) if (! plugged[j]) in[j] = 0.0;
    }

    void solveNets()
    {
        for (int i = 0; i < numNets; ++i)
        {
            const Net& net = nets[i];
            double num = 0.0, den = net.gIn;
            for (int k = 0; k < net.numOut; ++k)
            {
                const int j = members[net.firstOut + k];
                const double g = 1.0 / (double) jackInfo (j).ohms;
                num += out[j] * g; den += g;
            }
            const double v = den > 0.0 ? num / den : 0.0;
            for (int k = 0; k < net.numIn; ++k) in[members[net.firstIn + k]] = v;
            netV[i] = v;
        }
    }

    // A trigger input: on when it is pulled to ground. An empty jack, or a plug with nothing driving
    // it, is held high by the input's own resistor to +15 V. EG-1 (KOD-A40046): the jack pulls R99 220k
    // down through D15; Tr5 lets go when its base, behind D14 and R98 100k / R94 33k, falls under about
    // 0.55 V, which is the jack below about 2.2 V.
    static constexpr double kTrigThreshold = 2.2;
    bool trigOn (int j) const
    {
        if (! plugged[j]) return false;
        const Net& net = nets[netOf[j]];
        if (net.numOut == 0) return false;
        return in[j] < kTrigThreshold;
    }

    // ---- Per host sample: knobs to coefficients -------------------------------------------------
    void smoothParams()
    {
        const double a = paramSmooth;
        for (int i = 0; i < kNumKnobs; ++i) sm.knob[i] += (float) ((target.knob[i] - sm.knob[i]) * a);
        bendZ += ((double) target.pitchBend - bendZ) * a;
        wheelZ += ((double) target.wheel - wheelZ) * a;
    }

    void updateControlRate()
    {
        using namespace detail;
        const float* k = sm.knob;

        // Keyboard interface
        const double semis = kbdNote + bendZ * (double) target.bendRange + (double) target.masterTune / 100.0;
        if (semis != kbdSemisSeen)
        {
            kbdSemisSeen = semis;
            out[jKbdHzV] = 0.008 * 440.0 * std::exp2 ((clampd (semis, 0.0, 135.0) - 69.0) / 12.0);   // an ideal source: no rail, so the top octaves play
        }
        out[jKbdOctV] = clampd ((semis - kOctVZeroNote) / 12.0, -kRail, kRail);
        out[jKbdWheel] = 5.0 * wheelZ;

        // VCO drift: slow wander of the exponential converter
        {
            const double a = 1.0 / (4.0 * fs);
            driftCents += -driftCents * a + 3.9 * (double) target.drift * std::sqrt (2.0 * a) * rng.gaussish();
        }
        vcoScale = target.scale == 0 ? 0.25 : target.scale == 1 ? 0.5 : target.scale == 2 ? 1.0 : 2.0;
        vcoFmA = taperA (k[kVcoFmA]); vcoFmB = taperA (k[kVcoFmB]);       // VR6, VR7 100k A
        vcoPitchOct = ((double) k[kVcoPitch] - 0.5) + driftCents / 1200.0; // +/-600 cents

        // VCF
        vcfKnobOct = ((double) k[kVcfCutoff] - 0.5) * kVcfKnobOctaves;
        vcfFcmOct = 2.0 * (double) k[kVcfFcm];                             // VR12 100k B: 2 octaves per volt at 10
        {
            // PEAK: R50 2.2k over VR10 10k B, wiper into R48 2.7k and R46 100 ohms
            const double p = k[kVcfPeak];
            const double lower = 10e3 * p, upper = 10e3 * (1.0 - p) + 2.2e3;
            const double rw = lower * upper / std::max (1.0, lower + upper);
            const double vw = lower / (lower + upper);
            vcfBeta = kPeakCalibration * vw * 100.0 / (2700.0 + 100.0 + rw);
        }

        vcaInt = taperA (k[kVcaIntensity]);                                // VR15 100k A
        for (int i = 0; i < 3; ++i)
        {
            // adding amplifier: 100k B pots loaded by 220k; 330k / 220k then 6.8k / 10k
            const double p = k[kAddCh1 + i];
            addGain[i] = 1.02 * p / (1.0 + p * (1.0 - p) * 100.0 / 220.0);
        }
        vsVolts = ((double) k[kVsVolts] - 0.5) * 10.0;
        hpGain = 2.0 * taperA (k[kHpLevel]);                               // VR13 100k A

        // Times and rates: every 16th sample is often enough
        if (++slowCount < 16) return;
        slowCount = 0;

        // VCA low cut: C23 0.0068 uF into R81 4.7k + VR14 1M C
        vcaHpA = hzCoeff (1.0 / (2.0 * kPi * 6.8e-9 * (4.7e3 + 1e6 * taperA (1.0 - k[kVcaLowCut]))), fsOs);

        // EG-1: C26 6.8 uF; attack through VR16 2M A from the R86/R87 divider, decay VR17 1M A, release VR19 1M A
        eg1A = rcCoeff ((470.0 + 250.0 + 2e6 * taperA (k[kEg1Attack])) * 6.8e-6, fsOs);
        eg1D = rcCoeff ((1000.0 + 250.0 + 1e6 * taperA (k[kEg1Decay])) * 6.8e-6, fsOs);
        eg1R = rcCoeff ((470.0 + 250.0 + 1e6 * taperA (k[kEg1Release])) * 6.8e-6, fsOs);
        eg1S = kEgTop * (double) k[kEg1Sustain];

        // EG-2: one-shots on C27 and C50 (10 uF) through VR20 and VR21 (2M A); attack and release on C31 3.3 uF
        eg2HoldTime = 0.693 * (2e6 * taperA (k[kEg2Hold])) * 10e-6;
        eg2DelayTime = 0.693 * (2e6 * taperA (k[kEg2Delay])) * 10e-6;
        eg2A = rcCoeff ((470.0 + 250.0 + 2e6 * taperA (k[kEg2Attack])) * 3.3e-6, fsOs);
        eg2R = rcCoeff ((470.0 + 250.0 + 2e6 * taperA (k[kEg2Release])) * 3.3e-6, fsOs);

        // MG: 0.1 to 25 Hz on the knob (VR24 100k B into the converter), 1 octave per volt at FM = 10
        mgBaseHz = 0.1 * std::pow (250.0, (double) k[kMgFreq]);
        mgFm = taperA (k[kMgFm]);

        itgA = rcCoeff ((100.0 + 2e6 * taperA (k[kItgTime])) * 1e-6, fsOs);      // VR10 2M A, C2 1 uF

        // S/H clock: 555 with R59 4.7k, R60 2.2k + VR 1M C, C14 4.7 uF
        {
            const double rb = 2.2e3 + 1e6 * taperA (1.0 - k[kShClock]);
            lastClockHz = 1.44 / ((4.7e3 + 2.0 * rb) * 4.7e-6);
            shDuty = rb / (4.7e3 + 2.0 * rb);                                    // part of the period CLOCK OUT is high
        }
        // Audio amplifier: VR12 1M B in series with R22 4.7k into IC13 (R109 1M)
        aampGain = 1e6 / (4.7e3 + 1e6 * (1.0 - (double) k[kAampLevel]));
    }

    // ---- One oversampled sample ----------------------------------------------------------------
    void tick()
    {
        using namespace detail;
        const float* k = sm.knob;

        // -- Keyboard trigger and trigger switch (S-trig: ground is on)
        if (retrigSamples > 0) --retrigSamples;
        out[jKbdTrig] = (heldCount > 0 && retrigSamples == 0) ? 0.0 : kTrigHigh;
        out[jTrigSwOut] = (target.trigButton || (target.notesPressTrig && heldCount > 0 && retrigSamples == 0)) ? 0.0 : kTrigHigh;
        out[jVsOut] = vsVolts;

        // -- VCO (KOD-A40044): Hz/V times the exponential converter, sawtooth core
        {
            const double hzv = plugged[jVcoHzV] ? std::max (0.0, in[jVcoHzV]) : kHzVNormal;
            const double oct = in[jVcoOctV] + in[jVcoFreqA] * vcoFmA + in[jVcoFreqB] * vcoFmB + vcoPitchOct;
            if (oct != vcoOctSeen) { vcoOctSeen = oct; vcoOctMul = std::exp2 (clampd (oct, -12.0, 12.0)); }   // the converter, only when its input moves
            const double f = std::min (hzv * kHzPerVolt * vcoScale * vcoOctMul, 22000.0);
            lastVcoHz = f;
            const double d = f * dt;
            // pulse width: the knob alone goes from a square to a sliver; with a plug in PWM it sets the depth
            double duty = plugged[jVcoPwm] ? 0.5 - 0.1 * in[jVcoPwm] * (double) k[kVcoPw]
                                           : 0.5 - 0.47 * (double) k[kVcoPw];
            duty = clampd (duty, 0.0, 1.0);

            const double before = vcoPhase;
            vcoPhase += d;
            if (vcoPhase >= 1.0)
            {
                vcoPhase -= 1.0;
                const double x = d > 0.0 ? clampd (vcoPhase / d, 0.0, 1.0) : 0.0;
                sawBlep.add (3.0, x);
                if (! vcoPulseHigh && duty > 0.0) { pulseBlep.add (3.0, x); vcoPulseHigh = true; }
            }
            const bool wantHigh = vcoPhase < duty;
            if (vcoPulseHigh && ! wantHigh)
            {
                const bool crossed = before < duty || vcoPhase < before;       // the ramp passed the threshold in this sample
                pulseBlep.add (-3.0, crossed && d > 0.0 ? clampd ((vcoPhase - duty) / d, 0.0, 1.0) : 0.0);
                vcoPulseHigh = false;
            }
            else if (! vcoPulseHigh && wantHigh) { pulseBlep.add (3.0, 0.0); vcoPulseHigh = true; }   // the width moved under the ramp

            const double sawOut = sawBlep.next (1.5 - 3.0 * vcoPhase);
            const double pulseOut = pulseBlep.next (vcoPulseHigh ? 1.5 : -1.5);
            // triangle: the sawtooth rectified (IC3, D3/D4), its reset glitch softened by C8
            triZ += ((2.0 * std::fabs (sawOut) - 1.5) - triZ) * triLp;
            out[jVcoSaw] = sawOut; out[jVcoPulse] = pulseOut; out[jVcoTri] = triZ;
        }

        // -- VCF (KOD-A40045)
        {
            const double oct = vcfKnobOct + vcfFcmOct * in[jVcfFcm];
            if (oct != vcfOctSeen)
            {
                vcfOctSeen = oct;
                lastVcfHz = clampd (kVcfCentreHz * std::exp2 (clampd (oct, -12.0, 12.0)), 4.0, std::min (28000.0, 0.42 * fsOs));
                vcfA = 1.4142135623730951 * 2.0 * fsOs * std::tan (kPi * lastVcfHz * dt);
            }
            const double a = vcfA;
            const double y = vcf.process (in[jVcfIn] + 2e-6 * rng.bipolar(), a, vcfBeta, 0.5 * dt);
            out[jVcfOut] = y * 0.752;      // output stage IC6b, set for unity in the pass band (estimated)
        }

        // -- VCA (KOD-A40045): low cut, CA3019 bridge, intensity
        {
            vcaHpZ += (in[jVcaIn] - vcaHpZ) * vcaHpA;
            const double sig = in[jVcaIn] - vcaHpZ;
            const double gain = clampd (in[jVcaCv], 0.0, 6.5) / 5.0;        // IC10 with D26: nothing below 0 V
            const double y = 4.0 * fastTanh (sig * 0.25) * gain * vcaInt;
            vcaOutZ += (y - vcaOutZ) * vcaOutHp;
            out[jVcaOut] = railClip (y - vcaOutZ);
        }

        // -- EG-1 (KOD-A40046)
        {
            const bool gate = trigOn (jEg1Trig);
            if (gate && ! eg1Gate) eg1Attack = true;
            if (! gate) eg1Attack = false;
            eg1Gate = gate;
            if (eg1Attack)
            {
                eg1 += (8.87 - eg1) * eg1A;                                  // towards R86 / R87 from +15 V
                if (eg1 >= kEgTop) { eg1 = kEgTop; eg1Attack = false; }
            }
            else if (gate) eg1 += (eg1S - eg1) * eg1D;
            else           eg1 += (0.0 - eg1) * eg1R;
            out[jEg1Out1] = eg1; out[jEg1Out2] = eg1 - kEgTop; out[jEg1Out3] = kEgTop - eg1;
        }

        // -- EG-2 (KOD-A40047): hold stretches the trigger, delay holds the attack back
        {
            const bool gate = trigOn (jEg2Trig);
            if (gate) eg2Hold = eg2HoldTime;
            else if (eg2Hold > 0.0) eg2Hold -= dt;
            const bool on = gate || eg2Hold > 0.0;
            if (on && ! eg2Held) eg2Delay = eg2DelayTime;
            eg2Held = on; eg2Gate = gate;
            if (on && eg2Delay > 0.0) eg2Delay -= dt;
            eg2On = on && eg2Delay <= 0.0;
            if (eg2On) eg2 += (5.0 - eg2) * eg2A;                            // towards R129 / R128
            else       eg2 += (0.0 - eg2) * eg2R;
            out[jEg2Out1] = eg2; out[jEg2Out2] = eg2 - 5.0;
            out[jEg2DelayTrig] = eg2On ? 0.0 : kTrigHigh;
        }

        // -- MG (KOD-A40048)
        {
            const double fm = in[jMgFreq] * mgFm;
            if (fm != mgFmSeen || mgBaseHz != mgBaseSeen)
            {
                mgFmSeen = fm; mgBaseSeen = mgBaseHz;
                lastMgHz = clampd (mgBaseHz * std::exp2 (clampd (fm, -8.0, 8.0)), 0.01, 200.0);
            }
            const double f = lastMgHz;
            mgPhase += f * dt;
            if (mgPhase >= 1.0) mgPhase -= 1.0;
            const double duty = clampd (plugged[jMgPwm] ? 0.5 - 0.1 * in[jMgPwm] * (double) k[kMgPw] : 1.0 - (double) k[kMgPw], 0.0, 1.0);
            out[jMgSawDown] = 2.5 - 5.0 * mgPhase;
            out[jMgSawUp] = -2.5 + 5.0 * mgPhase;
            out[jMgTri] = 2.5 - 10.0 * std::fabs (mgPhase - 0.5);
            out[jMgPulse] = mgPhase < duty ? 5.0 : 0.0;
        }

        // -- Adding amplifier, integrator, inverter
        out[jAddOut] = railClip (in[jAddIn1] * addGain[0] + in[jAddIn2] * addGain[1] + in[jAddIn3] * addGain[2]);
        itg += (in[jItgIn] - itg) * itgA;
        out[jItgOut] = itg;
        out[jInvOut] = railClip (-in[jInvIn]);

        // -- Modulation VCA: lamp and photocell (KOD-A40043)
        {
            const double x = clampd ((in[jMvcaCv] - 0.55) / 4.45, 0.0, 2.2);
            const double want = x * std::sqrt (x);                           // photocell conductance against lamp current (estimated)
            mvcaG += (want - mvcaG) * (want > mvcaG ? mvcaUp : mvcaDown);
            out[jMvcaOut] = railClip (in[jMvcaIn] * mvcaG);
        }

        // -- Ring modulator: RC4200, A x B / 3
        out[jRmOut] = railClip (railClip (in[jRmA]) * railClip (in[jRmB])) / 3.0;

        // -- Noise (KOD-A40042): white, and white through C9 across R29 as "pink"
        {
            const double x = rng.gaussish() * noiseAmp;
            const double white = nb0 * x + nz1;
            nz1 = nb1 * x - na1 * white + nz2;
            nz2 = nb2 * x - na2 * white;
            pink += (white * 22.0 - pink) * pinkA;
            out[jNoiseWhite] = white; out[jNoisePink] = pink;
        }

        // -- Sample and hold (KOD-A40040): samples as the clock falls to ground
        {
            shPhase += lastClockHz * dt;
            if (shPhase >= 1.0) shPhase -= 1.0;
            shClockHigh = shPhase < shDuty;
            out[jShClockOut] = shClockHigh ? kTrigHigh : 0.0;
            const double clock = plugged[jShClockIn] ? (nets[netOf[jShClockIn]].numOut > 0 ? in[jShClockIn] : kTrigHigh)
                                                     : out[jShClockOut];
            const bool high = shInHigh ? clock > 1.2 : clock > 1.5;
            if (shInHigh && ! high) shValue = in[jShIn];
            shInHigh = high;
            out[jShOut] = shValue;
        }

        // -- Divider (KOD-A40041): threshold about 1 V, 4013 flip-flops, trigger-level outputs
        {
            const double v = (plugged[jDivIn] && nets[netOf[jDivIn]].numOut > 0) ? in[jDivIn] : kTrigHigh;
            const bool high = divInHigh ? v > 0.9 : v > 1.1;
            if (divInHigh && ! high)
            {
                div2On = ! div2On;
                if (div2On) div4On = ! div4On;
            }
            divInHigh = high;
            out[jDiv2] = div2On ? 0.0 : kTrigHigh;
            out[jDiv4] = div4On ? 0.0 : kTrigHigh;
        }

        // -- Audio amplifier (KOD-A40042): gain, envelope follower, trigger
        {
            const double a = in[jAampIn] * aampGain;
            aampZ += (a - aampZ) * aampHp;
            const double v2 = railClip ((a - aampZ) * 22.0);                 // IC13: R111 220k / 10k
            out[jAampOut] = v2 * 0.128;                                      // R98 15k / R94 2.2k
            ef1 += (std::fabs (v2) - ef1) * efA1;
            ef2 += (ef1 - ef2) * efA2;
            const double ef = std::min (ef2 * 0.58, 5.5);
            out[jAampEnv] = ef;
            aampTrigOn = aampTrigOn ? ef > 0.7 : ef > 1.0;
            out[jAampTrig] = aampTrigOn ? 0.0 : kTrigHigh;
        }

        // -- Voltmeter: DC plus the peak-to-peak value of the AC input
        {
            const double ac = in[jVmAc];
            acPeakHi = std::max (ac, acPeakHi + (ac - acPeakHi) * meterA * 0.2);
            acPeakLo = std::min (ac, acPeakLo + (ac - acPeakLo) * meterA * 0.2);
            const double v = in[jVmDc] + (plugged[jVmAc] ? acPeakHi - acPeakLo : 0.0);
            meter += (v - meter) * meterA;
        }
    }

    void flushDenormals()
    {
        auto f = [] (double& v) { if (std::fabs (v) < 1e-30) v = 0.0; };
        f (eg1); f (eg2); f (itg); f (mvcaG); f (pink); f (nz1); f (nz2); f (ef1); f (ef2); f (aampZ);
        f (vcaHpZ); f (vcaOutZ); f (triZ); f (vcf.v2); f (vcf.w); f (vcf.s1p); f (vcf.s2p); f (meter);
        f (acPeakHi); f (acPeakLo);
    }

    // ---- Keyboard --------------------------------------------------------------------------------
    void removeHeld (int index)
    {
        for (int i = index; i + 1 < heldCount; ++i) held[(size_t) i] = held[(size_t) i + 1];
        --heldCount;
    }
    void pickNote()
    {
        if (heldCount == 0) return;                 // the CV stays where the last key left it
        int n = held[(size_t) heldCount - 1];
        if (target.priority == 1) for (int i = 0; i < heldCount; ++i) n = std::max (n, held[(size_t) i]);
        if (target.priority == 2) for (int i = 0; i < heldCount; ++i) n = std::min (n, held[(size_t) i]);
        kbdNote = n;
    }

    double fs = 48000.0, fsOs = 192000.0, dt = 1.0 / 192000.0;
    int os = 4;
    Params target, sm;
    Patch patch;
    double paramSmooth = 1.0;
    detail::Rng rng;
    detail::Decimator decim;

    // nets
    double out[kNumJacks] = {}, in[kNumJacks] = {};
    bool plugged[kNumJacks] = {};
    int netOf[kNumJacks] = {};
    Net nets[kNumJacks] = {};
    double netV[kNumJacks] = {};
    int members[kNumJacks * 2] = {};
    int numNets = 0, numMembers = 0;

    // VCO
    double vcoPhase = 0, triZ = 0, triLp = 1, driftCents = 0;
    detail::Blep4 sawBlep, pulseBlep;
    double vcoScale = 1, vcoFmA = 0, vcoFmB = 0, vcoPitchOct = 0, lastVcoHz = 0;
    bool vcoPulseHigh = true;
    // VCF
    DiodeBridgeFilter vcf;
    double vcfKnobOct = 0, vcfFcmOct = 0, vcfBeta = 0, lastVcfHz = 0, vcfOctSeen = 1e9, vcfA = 0;
    double vcoOctSeen = 1e9, vcoOctMul = 1, mgFmSeen = 1e9, mgBaseSeen = -1;
    // VCA
    double vcaHpZ = 0, vcaHpA = 1, vcaInt = 1, vcaOutZ = 0, vcaOutHp = 0;
    // EGs
    double eg1 = 0, eg1A = 1, eg1D = 1, eg1R = 1, eg1S = 0;
    bool eg1Gate = false, eg1Attack = false;
    double eg2 = 0, eg2A = 1, eg2R = 1, eg2Hold = 0, eg2Delay = 0, eg2HoldTime = 0, eg2DelayTime = 0;
    bool eg2Gate = false, eg2Held = false, eg2On = false;
    // MG
    double mgPhase = 0, mgBaseHz = 1, mgFm = 0, lastMgHz = 0;
    // utilities
    double addGain[3] = { 0, 0, 0 }, vsVolts = 0, itg = 0, itgA = 1, mvcaG = 0, mvcaUp = 1, mvcaDown = 1;
    // S/H, noise, divider
    double shValue = 0, shPhase = 0, shDuty = 0.5, lastClockHz = 1;
    bool shClockHigh = false, shInHigh = true;
    double nb0 = 1, nb1 = 0, nb2 = 0, na1 = 0, na2 = 0, nz1 = 0, nz2 = 0, noiseAmp = 1, pink = 0, pinkA = 1;
    bool divInHigh = true, div2On = false, div4On = false;
    // audio amp, headphone amp, meter
    double aampGain = 1, aampZ = 0, aampHp = 0, ef1 = 0, ef2 = 0, efA1 = 1, efA2 = 1, hpGain = 0;
    bool aampTrigOn = false;
    double acPeakHi = 0, acPeakLo = 0, meter = 0, meterA = 1;
    // keyboard interface
    std::array<int, 16> held {};
    int heldCount = 0, kbdNote = 60, retrigSamples = 0;
    double wheelZ = 0, bendZ = 0, extPrev = 0, extTrigPrev = 0, extBPrev = 0, extCPrev = 0, kbdSemisSeen = -1;
    int slowCount = 15;
};

} // namespace ms50
