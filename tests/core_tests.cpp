// Engine tests. Each value is checked against the schematic or the owner's manual, not against the model's own output.
#include "../core/Presets.h"

#include <cstdio>
#include <functional>
#include <string>

using namespace ms50;

static int failures = 0, checks = 0;
static void check (bool ok, const std::string& what)
{
    ++checks;
    if (! ok) { ++failures; std::printf ("FAIL  %s\n", what.c_str()); }
}
static void near (double value, double want, double tolerance, const std::string& what)
{
    ++checks;
    if (! (std::fabs (value - want) <= tolerance))
    {
        ++failures;
        std::printf ("FAIL  %s: %.6g, expected %.6g +/- %.3g\n", what.c_str(), value, want, tolerance);
    }
}
static double cents (double f, double ref) { return 1200.0 * std::log2 (f / ref); }
static double db (double v) { return 20.0 * std::log10 (std::max (v, 1e-12)); }

struct Rig
{
    Engine e;
    Params p;
    Patch patch;
    double fs;
    explicit Rig (double rate = 48000.0) : fs (rate)
    {
        p.drift = 0.0f;
        for (auto& k : p.knob) k = 0.0f;
        p.knob[kVcoPitch] = 0.5f; p.knob[kVsVolts] = 0.5f; p.knob[kVcaIntensity] = 1.0f; p.knob[kVcfCutoff] = 1.0f;
        e.setParams (p);
        e.prepare (fs);
    }
    void cable (const char* a, const char* b)
    {
        const bool ok = patch.add (jackFromId (a), jackFromId (b));
        if (! ok) { std::printf ("bad cable %s -> %s\n", a, b); ++failures; }
        e.setPatch (patch);
    }
    void set (int knob, double panel) { p.knob[knob] = (float) (panel / 10.0); e.setParams (p); }
    void apply() { e.setParams (p); }
    std::vector<float> run (double seconds, const std::function<void (int)>& perSample = nullptr)
    {
        const int n = (int) (seconds * fs);
        std::vector<float> out ((size_t) n);
        if (perSample == nullptr) { e.process (nullptr, out.data(), n); return out; }
        for (int i = 0; i < n; ++i) { perSample (i); e.process (nullptr, &out[(size_t) i], 1); }
        return out;
    }
};

// Frequency from positive-going zero crossings, interpolated.
static double measureHz (const std::vector<float>& x, double fs, size_t from = 0)
{
    double mean = 0; for (size_t i = from; i < x.size(); ++i) mean += x[i]; mean /= (double) (x.size() - from);
    double first = -1, last = -1; int count = 0;
    for (size_t i = from + 1; i < x.size(); ++i)
    {
        const double a = x[i - 1] - mean, b = x[i] - mean;
        if (a < 0 && b >= 0)
        {
            const double t = (double) (i - 1) + a / (a - b);
            if (first < 0) first = t; else ++count;
            last = t;
        }
    }
    return count > 0 ? count * fs / (last - first) : 0.0;
}
static double rms (const std::vector<float>& x, size_t from = 0)
{
    double s = 0; for (size_t i = from; i < x.size(); ++i) s += (double) x[i] * x[i];
    return std::sqrt (s / (double) std::max<size_t> (1, x.size() - from));
}
static double peak (const std::vector<float>& x, size_t from = 0)
{
    double m = 0; for (size_t i = from; i < x.size(); ++i) m = std::max (m, (double) std::fabs (x[i]));
    return m;
}
static double volts (double sample) { return sample / Engine::kVoltsToFullScale; }

// The trace of one jack over time, in volts.
static std::vector<float> trace (Rig& r, int jack, double seconds)
{
    std::vector<float> v;
    r.run (seconds, [&] (int) { v.push_back ((float) r.e.jackVolts (jack)); });
    return v;
}

static void testVcoPitch()
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        Rig r (fs);
        r.cable ("kbd.hzv", "vco.hzv"); r.cable ("vco.saw", "amp.in");
        r.e.noteOn (69);
        auto x = r.run (1.0);
        // Hz/V: 8 mV per Hz at 8' (manual p. 16); the interface gives A = 440 Hz -> 3.52 V
        near (cents (measureHz (x, fs, (size_t) (0.1 * fs)), 440.0), 0.0, 1.0, "A4 at 8', " + std::to_string ((int) fs) + " Hz, cents");
        // a held note stays put: the last 100 ms against the first
        std::vector<float> early (x.begin() + (int) (0.1 * fs), x.begin() + (int) (0.4 * fs)), late (x.end() - (int) (0.3 * fs), x.end());
        near (cents (measureHz (late, fs), measureHz (early, fs)), 0.0, 0.5, "held note does not move");
    }
    const double want[4] = { 110.0, 220.0, 440.0, 880.0 };   // 32', 16', 8', 4'
    for (int s = 0; s < 4; ++s)
    {
        Rig r; r.p.scale = s; r.apply();
        r.cable ("kbd.hzv", "vco.hzv"); r.cable ("vco.pulse", "amp.in");
        r.e.noteOn (69);
        near (cents (measureHz (r.run (0.6), 48000.0, 4800), want[s]), 0.0, 1.0, "scale " + std::to_string (s));
    }
    {   // lowest and highest notes of a five-octave keyboard
        for (int note : { 36, 96 })
        {
            Rig r; r.cable ("kbd.hzv", "vco.hzv"); r.cable ("vco.saw", "amp.in");
            r.e.noteOn (note);
            near (cents (measureHz (r.run (1.0), 48000.0, 4800), 440.0 * std::exp2 ((note - 69) / 12.0)), 0.0, 1.0, "note " + std::to_string (note));
        }
    }
    {   // nothing in Hz/V: the jack's contact puts R43/R41 on the input, 15 V / 11 = 1.364 V -> 170.5 Hz
        Rig r; r.cable ("vco.saw", "amp.in");
        near (measureHz (r.run (1.0), 48000.0, 4800), 15.0 / 11.0 * 125.0, 0.2, "Hz/V jack empty");
    }
    {   // OCT/V: one volt, one octave. The voltage supply gives the volt (knob 6 = +1 V), loaded by the input.
        Rig r; r.cable ("vco.saw", "amp.in"); r.cable ("vs.out", "vco.octv"); r.set (kVsVolts, 6.0);
        const double v = 1.0 * 110e3 / (110e3 + 1e3);
        near (cents (measureHz (r.run (1.0), 48000.0, 4800), 15.0 / 11.0 * 125.0 * std::exp2 (v)), 0.0, 2.0, "OCT/V one volt");
    }
    {   // FM A at 10: one octave per volt (manual p. 16); PITCH +/-600 cents (specifications)
        Rig r; r.cable ("vco.saw", "amp.in"); r.cable ("vs.out", "vco.freqa"); r.set (kVsVolts, 7.0); r.set (kVcoFmA, 10.0);
        near (cents (measureHz (r.run (1.0), 48000.0, 4800), 15.0 / 11.0 * 125.0), 2400.0 * 100.0 / 101.0, 3.0, "FM A, 2 V at full intensity");
        Rig q; q.cable ("vco.saw", "amp.in"); q.set (kVcoPitch, 10.0);
        near (cents (measureHz (q.run (1.0), 48000.0, 4800), 15.0 / 11.0 * 125.0), 600.0, 1.0, "PITCH at +5");
    }
    {   // pitch bend: 2 semitones by default
        Rig r; r.cable ("kbd.hzv", "vco.hzv"); r.cable ("vco.saw", "amp.in");
        r.e.noteOn (69); r.p.pitchBend = 1.0f; r.apply();
        near (cents (measureHz (r.run (1.0), 48000.0, 9600), 440.0), 200.0, 1.0, "pitch bend");
    }
}

static void testVcoLevels()
{
    Rig r; r.cable ("kbd.hzv", "vco.hzv"); r.cable ("vco.saw", "junc.1");
    r.e.noteOn (57);
    // outputs 3 Vp-p (specifications)
    for (int j : { (int) jVcoSaw, (int) jVcoPulse, (int) jVcoTri })
    {
        auto v = trace (r, j, 0.3);
        float lo = 1e9f, hi = -1e9f;
        for (size_t i = 4800; i < v.size(); ++i) { lo = std::min (lo, v[i]); hi = std::max (hi, v[i]); }
        near (hi - lo, 3.0, j == jVcoTri ? 0.25 : 0.45, std::string ("3 Vp-p at ") + jackInfo (j).id);
    }
    {   // pulse width: square at 0, narrow at 10
        Rig q; q.cable ("kbd.hzv", "vco.hzv"); q.e.noteOn (57);
        auto duty = [&] { auto v = trace (q, jVcoPulse, 0.3); int hi = 0, n = 0; for (size_t i = 4800; i < v.size(); ++i) { ++n; if (v[i] > 0) ++hi; } return (double) hi / n; };
        near (duty(), 0.5, 0.01, "pulse width at 0");
        q.set (kVcoPw, 10.0);
        check (duty() < 0.06 && duty() > 0.005, "pulse width at 10 is a sliver");
    }
}

static void testEnvelopes()
{
    {   // EG-1: C26 6.8 uF. Attack at 0: 720 ohms, towards 8.87 V, ends at the top (4.96 V): 0.82 tau = 4.0 ms
        Rig r; r.cable ("kbd.trig", "eg1.trig");
        r.set (kEg1Decay, 5.0); r.set (kEg1Sustain, 6.0); r.set (kEg1Release, 5.0);
        r.run (0.1);
        r.e.noteOn (60);
        auto v = trace (r, jEg1Out1, 8.0);
        size_t top = 0; for (size_t i = 0; i < v.size(); ++i) if (v[i] >= Engine::kEgTop - 1e-3) { top = i; break; }
        near (top / 48000.0, 0.0040, 0.0008, "EG-1 shortest attack");
        near (v.back(), Engine::kEgTop * 0.6, 0.002, "EG-1 sustain level at 6");
        // decay: 1.25k + 1M * taper(0.5) = 101.25k -> tau 0.69 s; after one tau 1/e of the way is left
        const double tau = (1250.0 + 1e6 * detail::taperA (0.5)) * 6.8e-6;
        const double atTau = v[top + (size_t) (tau * 48000.0)];
        near ((atTau - v.back()) / (Engine::kEgTop - v.back()), std::exp (-1.0), 0.02, "EG-1 decay time constant");
        // the three outputs (manual p. 22): OUT 2 ends at 0 V, OUT 3 is the reverse
        near (r.e.jackVolts (jEg1Out2), v.back() - Engine::kEgTop, 1e-6, "EG-1 OUT 2");
        near (r.e.jackVolts (jEg1Out3), Engine::kEgTop - v.back(), 1e-6, "EG-1 OUT 3");
        r.e.noteOff (60);
        auto rel = trace (r, jEg1Out1, 2.0);
        const double tauR = (720.0 + 1e6 * detail::taperA (0.5)) * 6.8e-6;
        near (rel[(size_t) (tauR * 48000.0)] / rel[0], std::exp (-1.0), 0.02, "EG-1 release time constant");
    }
    {   // EG-1 longest attack: 2M into 6.8 uF, 0.82 tau = 11.2 s
        Rig r; r.cable ("kbd.trig", "eg1.trig"); r.set (kEg1Attack, 10.0); r.set (kEg1Sustain, 10.0);
        r.run (0.1);
        r.e.noteOn (60);
        auto v = trace (r, jEg1Out1, 13.0);
        size_t top = 0; for (size_t i = 0; i < v.size(); ++i) if (v[i] >= Engine::kEgTop - 1e-3) { top = i; break; }
        near (top / 48000.0, 2e6 * 6.8e-6 * std::log (8.87 / (8.87 - Engine::kEgTop)), 0.3, "EG-1 longest attack");
    }
    {   // EG-2: delay then attack; hold keeps it on after the trigger; the delayed trigger follows (manual p. 25)
        Rig r; r.cable ("kbd.trig", "eg2.trig");
        r.set (kEg2Delay, 5.0); r.set (kEg2Hold, 5.0);
        const double one = 0.693 * 2e6 * detail::taperA (0.5) * 10e-6;      // 1.39 s for each one-shot at 5
        r.run (0.1);
        r.e.noteOn (60);
        auto on = trace (r, jEg2Out1, 2.0);
        size_t start = 0; for (size_t i = 0; i < on.size(); ++i) if (on[i] > 0.05) { start = i; break; }
        near (start / 48000.0, one, 0.02, "EG-2 delay at 5");
        near (on.back(), 5.0, 0.01, "EG-2 level");
        near (r.e.jackVolts (jEg2Out2), on.back() - 5.0, 1e-9, "EG-2 OUT 2 ends at 0 V");
        near (r.e.jackVolts (jEg2DelayTrig), 0.0, 1e-9, "delayed trigger is on");
        r.e.noteOff (60);
        auto off = trace (r, jEg2Out1, 2.0);
        size_t fall = 0; for (size_t i = 0; i < off.size(); ++i) if (off[i] < 4.9) { fall = i; break; }
        near (fall / 48000.0, one, 0.03, "EG-2 hold at 5");
        near (r.e.jackVolts (jEg2DelayTrig), Engine::kTrigHigh, 1e-9, "delayed trigger is off");
    }
}

static void testMg()
{
    // 0.1 Hz to 25 Hz on the knob, 0.01 to 200 Hz with FM (manual p. 26)
    const double want[3] = { 0.1, std::sqrt (2.5), 25.0 };
    for (int i = 0; i < 3; ++i)
    {
        Rig r; r.set (kMgFreq, i * 5.0);
        r.run (0.05);
        near (r.e.mgHz(), want[i], want[i] * 0.01, "MG frequency at " + std::to_string (i * 5));
    }
    Rig r; r.set (kMgFreq, 10.0); r.set (kMgPw, 5.0); r.run (0.1);
    auto tri = trace (r, jMgTri, 0.5);
    near (measureHz (tri, 48000.0), 25.0, 0.3, "MG 25 Hz measured");
    float lo = 9, hi = -9; for (float v : tri) { lo = std::min (lo, v); hi = std::max (hi, v); }
    near (lo, -2.5, 0.02, "MG triangle -2.5 V"); near (hi, 2.5, 0.02, "MG triangle +2.5 V");
    auto pulse = trace (r, jMgPulse, 0.5);
    lo = 9; hi = -9; for (float v : pulse) { lo = std::min (lo, v); hi = std::max (hi, v); }
    near (lo, 0.0, 1e-6, "MG rectangle 0 V"); near (hi, 5.0, 1e-6, "MG rectangle +5 V");
    r.set (kMgPw, 0.0); r.run (0.05); auto all = trace (r, jMgPulse, 0.2);
    check (*std::min_element (all.begin(), all.end()) > 4.9f, "MG PW fully one way: stays at +5 V");
    r.set (kMgPw, 10.0); r.run (0.05); all = trace (r, jMgPulse, 0.2);
    check (*std::max_element (all.begin(), all.end()) < 0.1f, "MG PW fully the other way: stays at 0 V");
    {   // FM: +5 V at full intensity raises 25 Hz five octaves, held at the 200 Hz limit
        Rig q; q.set (kMgFreq, 10.0); q.set (kMgFm, 10.0); q.set (kVsVolts, 10.0); q.cable ("vs.out", "mg.freq");
        q.run (0.05); near (q.e.mgHz(), 200.0, 0.01, "MG upper limit");
        q.set (kMgFreq, 0.0); q.set (kVsVolts, 6.0); q.run (0.2);
        near (q.e.mgHz(), 0.1 * std::exp2 (1.0 * 100.0 / 101.0), 0.003, "MG FM one volt, one octave");
    }
}

static void testFilter()
{
    {   // PEAK below 8: quiet. At 8 and above the filter sings by itself (manual p. 19), near the cutoff.
        Rig r; r.cable ("vcf.out", "amp.in"); r.set (kVcfCutoff, 5.0); r.set (kVcfPeak, 7.0);
        check (volts (peak (r.run (1.0), 24000)) < 0.01, "VCF at PEAK 7 does not oscillate");
        r.set (kVcfPeak, 8.5);
        auto x = r.run (2.0);
        check (volts (peak (x, 48000)) > 0.5, "VCF at PEAK 8.5 oscillates");
        near (cents (measureHz (x, 48000.0, 48000), Engine::kVcfCentreHz), 0.0, 120.0, "self-oscillation near the cutoff");
        r.set (kVcfPeak, 10.0);
        x = r.run (1.0);
        check (volts (peak (x, 24000)) < 4.0, "self-oscillation held by the feedback diodes");
    }
    {   // FcM at 10: two octaves per volt (manual p. 19). Measured on the self-oscillation.
        Rig r; r.cable ("vcf.out", "amp.in"); r.set (kVcfCutoff, 5.0); r.set (kVcfPeak, 9.0);
        const double f0 = measureHz (r.run (1.5), 48000.0, 24000);
        r.cable ("vs.out", "vcf.fcm"); r.set (kVcfFcm, 10.0); r.set (kVsVolts, 6.0);
        const double f1 = measureHz (r.run (1.5), 48000.0, 24000);
        near (cents (f1, f0), 2400.0 * 100.0 / 101.0, 40.0, "FcM two octaves per volt");
    }
    {   // 12 dB per octave: a triangle two octaves above the cutoff against one two octaves below
        auto level = [] (int note, double fs)
        {
            Rig r (fs); r.cable ("kbd.hzv", "vco.hzv"); r.cable ("vco.tri", "add.in1"); r.cable ("add.out", "vcf.in"); r.cable ("vcf.out", "amp.in");
            r.set (kAddCh1, 3.0); r.set (kVcfCutoff, 10.0 * (0.5 + std::log2 (500.0 / Engine::kVcfCentreHz) / Engine::kVcfKnobOctaves));
            r.e.noteOn (note);
            return rms (r.run (0.6), (size_t) (0.3 * fs));
        };
        const double low = level (47, 48000.0), high = level (95, 48000.0);    // 123 Hz and 1976 Hz around 500 Hz
        near (db (high / low), -24.0, 4.0, "VCF slope two octaves above the cutoff");
        for (double fs : { 44100.0, 96000.0, 192000.0 })
            near (db (level (95, fs) / high), 0.0, 0.5, "VCF level at " + std::to_string ((int) fs));
    }
    {   // pass band: a 3 Vp-p triangle comes out near its own level with the filter open
        Rig r; r.cable ("kbd.hzv", "vco.hzv"); r.cable ("vco.tri", "vcf.in"); r.cable ("vcf.out", "amp.in");
        r.e.noteOn (57);
        const double out = volts (peak (r.run (0.5), 12000));
        check (out > 0.8 && out < 1.5, "VCF at 3 Vp-p in: the feedback diodes of IC4 hold the peaks back");
        // small signals pass one to one
        Rig q; q.cable ("kbd.hzv", "vco.hzv"); q.cable ("vco.tri", "add.in1"); q.cable ("add.out", "vcf.in"); q.cable ("vcf.out", "amp.in");
        q.set (kAddCh1, 2.0); q.e.noteOn (57); q.run (0.3);
        std::vector<float> a, b; q.run (0.3, [&] (int) { a.push_back ((float) q.e.jackVolts (jAddOut)); b.push_back ((float) q.e.jackVolts (jVcfOut)); });
        near (db (rms (b) / rms (a)), 0.0, 0.6, "VCF pass band gain, small signal");
    }
}

static void testUtilities()
{
    {   // ring modulator: (-2 V) x (+3 V) / 3 = -2 V (manual p. 34)
        Rig r; r.cable ("vs.out", "rm.a"); r.cable ("eg1.out3", "rm.b");
        r.set (kVsVolts, 3.0);                                // -2 V, and EG-1 OUT 3 rests at +4.96 V
        r.run (0.05);
        const double a = -2.0 * 100.0 / 101.0, b = Engine::kEgTop * 100.0 / 101.0;
        near (r.e.jackVolts (jRmOut), a * b / 3.0, 0.01, "ring modulator A x B / 3");
    }
    {   // inverter and adding amplifier at full level: one to one (manual p. 28, 32)
        Rig r; r.cable ("vs.out", "inv.in"); r.cable ("inv.out", "add.in1"); r.set (kVsVolts, 8.0); r.set (kAddCh1, 10.0);
        r.run (0.05);
        near (r.e.jackVolts (jInvOut), -3.0 * 100.0 / 101.0, 0.01, "inverter");
        near (r.e.jackVolts (jAddOut), -3.0 * (100.0 / 101.0) * (100.0 / 100.47) * 1.02, 0.03, "adding amplifier, level 10");
    }
    {   // junctions join in parallel; two outputs there share by their output resistors (1k and 470 ohms)
        Rig r; r.cable ("vs.out", "junc.1"); r.cable ("trigsw.out", "junc.2"); r.cable ("junc.3", "vm.dc"); r.set (kVsVolts, 3.0);
        r.run (0.05);
        const double g1 = 1.0 / 1000.0, g2 = 1.0 / 470.0, gl = 1.0 / 240e3;
        near (r.e.netVolts (jVmDc), (-2.0 * g1 + Engine::kTrigHigh * g2) / (g1 + g2 + gl), 1e-4, "two outputs on one junction");
        r.run (2.0);
        near (r.e.meterVolts(), r.e.netVolts (jVmDc), 0.01, "voltmeter DC");
    }
    {   // integrator: 2M at 10 into 1 uF is 2 s
        Rig r; r.cable ("vs.out", "itg.in"); r.set (kItgTime, 10.0); r.set (kVsVolts, 5.0);
        r.run (0.5);
        r.set (kVsVolts, 10.0);
        auto v = trace (r, jItgOut, 2.2);
        near (v[(size_t) (2.0 * 48000)] / (5.0 * 100.0 / 101.0), 1.0 - std::exp (-1.0), 0.03, "integrator time constant at 10");
    }
    {   // modulation VCA: closed at 0 V, one to one at +5 V, passes DC (manual p. 33)
        Rig r; r.cable ("vs.out", "mvca.in"); r.cable ("kbd.wheel", "mvca.cv"); r.set (kVsVolts, 9.0);
        r.run (0.3);
        near (r.e.jackVolts (jMvcaOut), 0.0, 0.01, "MVCA closed at 0 V");
        r.p.wheel = 1.0f; r.apply(); r.run (1.0);
        near (r.e.jackVolts (jMvcaOut), 4.0 * 100.0 / 101.0, 0.12, "MVCA open at +5 V");
    }
    {   // VCA: 0 V closes it, +5 V opens it; nothing below 0 V (manual p. 20)
        Rig r; r.cable ("kbd.hzv", "vco.hzv"); r.cable ("vco.tri", "vca.in"); r.cable ("vca.out", "amp.in"); r.cable ("vs.out", "vca.cv");
        r.e.noteOn (57);
        r.set (kVsVolts, 5.0); check (volts (peak (r.run (0.3), 4800)) < 1e-3, "VCA closed at 0 V");
        r.set (kVsVolts, 0.0); check (volts (peak (r.run (0.3), 4800)) < 1e-3, "VCA closed at -5 V");
        r.set (kVsVolts, 10.0); near (volts (peak (r.run (0.5), 12000)), 1.5, 0.2, "VCA open at +5 V");
        const double open = rms (r.run (0.3));
        r.set (kVcaIntensity, 5.0); near (db (rms (r.run (0.3), 4800) / open), -20.0, 1.0, "VCA intensity at 5: audio taper");
        r.set (kVcaIntensity, 10.0); r.set (kVcaLowCut, 10.0);                  // 4.98 kHz against a 220 Hz note
        check (db (rms (r.run (0.3), 4800) / open) < -12.0, "low cut filter removes the fundamental");
    }
}

static void testClocks()
{
    {   // S/H clock: 555, 1.44 / ((Ra + 2 Rb) C). Fastest: Ra 4.7k, Rb 2.2k, C 4.7 uF = 33.7 Hz
        Rig r; r.set (kShClock, 10.0);
        r.run (0.1); auto c = trace (r, jShClockOut, 4.0);
        near (measureHz (c, 48000.0), 1.44 / (9.1e3 * 4.7e-6), 0.3, "S/H clock at 10");
        r.set (kShClock, 0.0); r.run (0.05);
        near (r.e.clockHz(), 1.44 / ((4.7e3 + 2.0 * 1.0022e6) * 4.7e-6), 0.002, "S/H clock at 0");
    }
    {   // S/H holds between clocks and takes a new value on each; the MG rectangle clocks it from outside
        Rig r; r.cable ("ng.white", "sh.in"); r.cable ("mg.pulse", "sh.clockin"); r.set (kMgFreq, 10.0); r.set (kMgPw, 5.0);
        auto v = trace (r, jShOut, 1.0);
        int steps = 0; for (size_t i = 1; i < v.size(); ++i) if (v[i] != v[i - 1]) ++steps;
        near (steps, 25, 1, "S/H steps once per MG cycle");
    }
    {   // divider: half and a quarter of the input frequency (manual p. 39)
        Rig r; r.cable ("mg.pulse", "div.in"); r.set (kMgFreq, 10.0); r.set (kMgPw, 5.0);
        auto d2 = trace (r, jDiv2, 2.0); auto d4 = trace (r, jDiv4, 2.0);
        near (measureHz (d2, 48000.0), 12.5, 0.2, "divider / 2");
        near (measureHz (d4, 48000.0), 6.25, 0.2, "divider / 4");
        near (*std::max_element (d2.begin(), d2.end()), Engine::kTrigHigh, 1e-6, "divider output high level");
    }
    {   // noise: white is flat, "pink" is white through 33 Hz; neither has DC
        Rig r; auto w = trace (r, jNoiseWhite, 2.0); auto p = trace (r, jNoisePink, 2.0);
        near (rms (w), 0.5, 0.05, "white noise level");
        double mean = 0; for (float v : w) mean += v; near (mean / (double) w.size(), 0.0, 0.01, "white noise has no DC");
        check (rms (p) > 0.25 && rms (p) < 1.0, "pink noise level");
        for (double fs : { 44100.0, 96000.0, 192000.0 })
        {
            Rig q (fs); auto x = trace (q, jNoiseWhite, 2.0);
            near (db (rms (x) / rms (w)), 0.0, 0.5, "white noise level at " + std::to_string ((int) fs));
        }
    }
}

static void testKeyboard()
{
    Rig r; r.cable ("kbd.trig", "eg1.trig"); r.set (kEg1Sustain, 10.0);
    check (! r.e.lampEg1(), "no key: trigger off");
    r.e.noteOn (60); r.run (0.01); check (r.e.lampEg1(), "key down: trigger on (ground)");
    near (r.e.jackVolts (jKbdTrig), 0.0, 1e-9, "trigger output at ground");
    // a second key retriggers; releasing it returns to the first; the trigger stays until all are up
    r.e.noteOn (64);
    bool opened = false; r.run (0.01, [&] (int) { if (! r.e.lampEg1()) opened = true; });
    check (opened, "second key retriggers");
    near (r.e.jackVolts (jKbdHzV), 0.008 * 440.0 * std::exp2 ((64 - 69) / 12.0), 1e-6, "last note wins");
    r.e.noteOff (64); r.run (0.01);
    near (r.e.jackVolts (jKbdHzV), 0.008 * 440.0 * std::exp2 ((60 - 69) / 12.0), 1e-6, "back to the held note");
    check (r.e.lampEg1(), "still on");
    r.e.noteOff (60); r.run (0.01);
    check (! r.e.lampEg1(), "all keys up: trigger off");
    near (r.e.jackVolts (jKbdHzV), 0.008 * 440.0 * std::exp2 ((60 - 69) / 12.0), 1e-6, "the CV stays after release");
    // a note-off for a key that was never pressed does nothing
    r.e.noteOn (62); r.e.noteOff (50); r.run (0.01); check (r.e.lampEg1(), "stray note-off ignored");
    // the trigger switch
    Rig q; q.cable ("trigsw.out", "eg1.trig"); q.p.trigButton = true; q.apply(); q.run (0.01);
    check (q.e.lampEg1(), "trigger switch");
    // an empty trigger input, or a cable with nothing at its other end, is off
    Rig o; o.cable ("eg1.trig", "junc.1"); o.run (0.01); check (! o.e.lampEg1(), "open trigger input is off");
}

static void testRatesAndRobustness()
{
    const auto& basic = factoryPresets()[0];
    double ref = 0.0;
    for (double fs : { 48000.0, 44100.0, 96000.0, 192000.0 })
    {
        Engine e; Params p = basic.params; p.drift = 0.0f; e.setParams (p); e.prepare (fs); e.setPatch (basic.patch);
        std::vector<float> x ((size_t) fs);
        e.noteOn (48); e.process (nullptr, x.data(), (int) x.size());
        const double level = rms (x, (size_t) (0.5 * fs));
        if (ref == 0.0) ref = level;
        near (db (level / ref), 0.0, 0.5, "basic patch level at " + std::to_string ((int) fs));
        check (peak (x) < 1.0, "basic patch below full scale");
        check (peak (x) > 0.05, "basic patch sounds");
    }
    {   // no cables: silence
        Rig r; r.e.noteOn (60);
        check (peak (r.run (0.5)) == 0.0, "no cables, no sound");
    }
    {   // random patches and knobs, block sizes 1 to 4096: always finite and bounded by the rails
        detail::Rng rng; rng.s = 12345u;
        for (int trial = 0; trial < 60; ++trial)
        {
            const double rates[] = { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 };
            const double fs = rates[trial % 5];
            Engine e; Params p;
            for (auto& k : p.knob) k = (float) rng.uniform();
            p.scale = (int) (rng.uniform() * 4.0) & 3;
            Patch patch;
            for (int c = 0; c < 30; ++c) patch.add ((int) (rng.uniform() * (double) kNumJacks), (int) (rng.uniform() * (double) kNumJacks));
            e.setParams (p); e.prepare (fs); e.setPatch (patch);
            e.noteOn (40 + trial);
            std::vector<float> x (4096), ext (4096);
            for (auto& v : ext) v = (float) (rng.bipolar() * 0.5);
            bool ok = true; int done = 0;
            while (done < (int) (0.4 * fs))
            {
                const int n = 1 + (int) (rng.uniform() * 4095.0);
                e.process (ext.data(), x.data(), n);
                for (int i = 0; i < n; ++i) if (! std::isfinite (x[(size_t) i]) || std::fabs (x[(size_t) i]) > 40.0f) ok = false;
                done += n;
            }
            check (ok, "random patch " + std::to_string (trial) + " stays finite");
        }
    }
    {   // every factory program loads its cables and sounds without clipping
        for (const auto& preset : factoryPresets())
        {
            check (preset.patch.count > 0, std::string ("cables of ") + preset.name);
            Engine e; Params p = preset.params; p.drift = 0.0f; e.setParams (p); e.prepare (48000.0); e.setPatch (preset.patch);
            std::vector<float> x (96000);
            e.noteOn (60, 1.0f);
            e.process (nullptr, x.data(), 48000);
            e.noteOff (60);
            e.process (nullptr, x.data() + 48000, 48000);
            check (peak (x) < 1.0, std::string (preset.name) + " below full scale");
        }
    }
}

static void testSideChain()
{
    // An SQ-10 on another track: Out 1 left is the pitch voltage, right the multiple trigger
    // (+5 V at rest, ground while the note sounds), both at 0.25 full scale per volt.
    Rig r; r.cable ("ext.out", "vco.octv"); r.cable ("ext.trig", "eg1.trig");
    const int n = 4800;
    std::vector<float> pitch ((size_t) n), trig ((size_t) n), x ((size_t) n);
    auto play = [&] (double volts, bool sounding)
    {
        std::fill (pitch.begin(), pitch.end(), (float) (volts * 0.25));
        std::fill (trig.begin(), trig.end(), (float) ((sounding ? 0.0 : 5.0) * 0.25));
        r.e.process (pitch.data(), trig.data(), x.data(), n);
    };
    play (0.0, false); check (! r.e.lampEg1(), "side-chain trigger at +5 V: off");
    const double f0 = r.e.vcoHz();
    play (1.0, true); check (r.e.lampEg1(), "side-chain trigger at ground: on");
    near (cents (r.e.vcoHz(), f0), 1200.0 * 110e3 / (110e3 + 100.0), 0.2, "1 V on side-chain left: one octave up on OCT/V (100 ohm into 110k)");
    near (r.e.jackVolts (jExtTrig), 0.0, 1e-9, "EXT TRIG carries the right channel");
    r.e.process (nullptr, x.data(), n); check (! r.e.lampEg1(), "no side-chain: EXT TRIG rests high");

    // the second side-chain: SQ-10 Out 2 (B left, C right) on EXT B and EXT C
    std::vector<float> b ((size_t) n, 2.0f * 0.25f), c ((size_t) n, 4.0f * 0.25f);
    r.e.process (pitch.data(), trig.data(), b.data(), c.data(), x.data(), n);
    near (r.e.jackVolts (jExtB), 2.0, 1e-6, "EXT B carries side-chain 2 left");
    near (r.e.jackVolts (jExtC), 4.0, 1e-6, "EXT C carries side-chain 2 right");
    r.e.process (nullptr, x.data(), n);
    near (r.e.jackVolts (jExtB), 0.0, 1e-9, "no second side-chain: EXT B at 0 V");
}

int main()
{
    testVcoPitch();
    testVcoLevels();
    testEnvelopes();
    testMg();
    testFilter();
    testUtilities();
    testClocks();
    testKeyboard();
    testSideChain();
    testRatesAndRobustness();
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
