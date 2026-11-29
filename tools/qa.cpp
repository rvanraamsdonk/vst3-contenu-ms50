// QA tool.
//   qa survey                    every factory program: peak, level, silent or clipping
//   qa regress <csv> [write]     level per 0.1 s of every program against the stored reference (1.5 dB)
//   qa bench [limit %]           CPU of the busiest program at 48 and 96 kHz; fails above the limit
//   qa alias                     inharmonic content of the top octaves at 48 kHz
#include "Phrase.h"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>

using namespace ms50;

static std::vector<double> levels (const std::vector<float>& x, double fs)
{
    std::vector<double> v;
    const size_t step = (size_t) (0.1 * fs);
    for (size_t i = 0; i + step <= x.size(); i += step) v.push_back (tools::rmsDb (x, i, i + step));
    return v;
}

static int survey()
{
    int bad = 0;
    std::vector<double> all;
    for (const auto& p : factoryPresets())
    {
        auto x = tools::renderProgram (p, 48000.0);
        bool slow = false;
        if (tools::peakDb (x) < -60.0) { x = tools::renderProgram (p, 48000.0, 24.0); slow = true; }   // a slow cycle of its own
        const double peak = tools::peakDb (x), level = tools::rmsDb (x, 0, x.size());
        const bool silent = peak < -60.0, clip = peak > -0.1;
        if (silent || clip) ++bad;
        all.push_back (level);
        std::printf ("%-22s peak %6.1f dBFS  rms %6.1f dB  %s\n", p.name, peak, level, silent ? "SILENT" : clip ? "CLIPPING" : slow ? "(24 s: runs on its own slow cycle)" : "");
    }
    std::sort (all.begin(), all.end());
    std::printf ("median level %.1f dB, %d of %d silent or clipping\n", all[all.size() / 2], bad, (int) all.size());
    return bad == 0 ? 0 : 1;
}

static int regress (const char* path, bool write)
{
    if (write)
    {
        std::ofstream f (path);
        for (const auto& p : factoryPresets())
        {
            f << p.name;
            for (double v : levels (tools::renderProgram (p, 48000.0), 48000.0)) { char b[32]; std::snprintf (b, sizeof b, ",%.2f", v); f << b; }
            f << "\n";
        }
        std::printf ("wrote %s\n", path);
        return 0;
    }
    std::ifstream f (path);
    if (! f) { std::printf ("no reference file %s\n", path); return 1; }
    std::map<std::string, std::vector<double>> ref;
    for (std::string line; std::getline (f, line);)
    {
        std::stringstream ss (line); std::string cell, name; std::getline (ss, name, ',');
        while (std::getline (ss, cell, ',')) ref[name].push_back (std::atof (cell.c_str()));
    }
    int bad = 0;
    for (const auto& p : factoryPresets())
    {
        const auto it = ref.find (p.name);
        if (it == ref.end()) { std::printf ("FAIL %s: no reference\n", p.name); ++bad; continue; }
        const auto now = levels (tools::renderProgram (p, 48000.0), 48000.0);
        double worst = 0.0;
        for (size_t i = 0; i < now.size() && i < it->second.size(); ++i)
            if (now[i] > -70.0 || it->second[i] > -70.0)      // below that, a tail's last digits are not compared
                worst = std::max (worst, std::fabs (now[i] - it->second[i]));
        if (worst > 1.5 || now.size() != it->second.size()) { std::printf ("FAIL %s: off by %.2f dB\n", p.name, worst); ++bad; }
    }
    std::printf ("%d programs, %d off the reference\n", (int) factoryPresets().size(), bad);
    return bad == 0 ? 0 : 1;
}

static int bench (double limit)
{
    double worst = 0.0;
    for (double fs : { 48000.0, 96000.0 })
    {
        for (const auto& p : factoryPresets())
        {
            Engine e; e.setParams (p.params); e.prepare (fs); e.setPatch (p.patch);
            std::vector<float> x (512);
            e.noteOn (48);
            const int blocks = (int) (4.0 * fs / 512.0);
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < blocks; ++b) e.process (nullptr, x.data(), 512);
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const double percent = 100.0 * secs / 4.0;
            worst = std::max (worst, percent);
            if (&p == &factoryPresets().front()) std::printf ("%-22s %6.0f Hz  %.2f%% of one core\n", p.name, fs, percent);
        }
    }
    std::printf ("worst program: %.2f%% (limit %.0f%%)\n", worst, limit);
    return worst <= limit ? 0 : 1;
}

// A sawtooth straight to the output at the top of the keyboard: everything that is not a harmonic.
static int alias()
{
    int bad = 0;
    for (int note : { 84, 96, 108 })
    {
        Engine e; Params p; p.drift = 0.0f; e.setParams (p); e.prepare (48000.0);
        Patch patch; patch.add (jKbdHzV, jVcoHzV); patch.add (jVcoSaw, jAmpIn); e.setPatch (patch);
        e.noteOn (note);
        const int n = 1 << 16;
        std::vector<float> x ((size_t) n + 4800);
        e.process (nullptr, x.data(), (int) x.size());
        const double f0 = e.vcoHz();
        // Goertzel on a fine grid, Hann window
        double fund = 0.0, worst = 0.0, worstHz = 0.0;
        for (double f = 40.0; f < 20000.0; f += 7.0)
        {
            double re = 0, im = 0;
            for (int i = 0; i < n; i += 1)
            {
                const double w = 0.5 - 0.5 * std::cos (2.0 * detail::kPi * i / n);
                const double ph = 2.0 * detail::kPi * f * i / 48000.0;
                re += w * x[(size_t) i + 4800] * std::cos (ph); im += w * x[(size_t) i + 4800] * std::sin (ph);
            }
            const double mag = std::sqrt (re * re + im * im);
            const double h = f / f0, off = std::fabs (h - std::round (h)) * f0;
            if (std::fabs (f - f0) < 8.0) fund = std::max (fund, mag);
            else if (off > 40.0 && mag > worst) { worst = mag; worstHz = f; }
        }
        const double rel = 20.0 * std::log10 (worst / std::max (fund, 1e-12));
        std::printf ("note %d (%.0f Hz): strongest inharmonic %.1f dB at %.0f Hz\n", note, f0, rel, worstHz);
        if (rel > -60.0) ++bad;
    }
    return bad == 0 ? 0 : 1;
}

int main (int argc, char** argv)
{
    const std::string cmd = argc > 1 ? argv[1] : "survey";
    if (cmd == "survey") return survey();
    if (cmd == "regress" && argc > 2) return regress (argv[2], argc > 3 && std::strcmp (argv[3], "write") == 0);
    if (cmd == "bench") return bench (argc > 2 ? std::atof (argv[2]) : 15.0);
    if (cmd == "alias") return alias();
    std::printf ("usage: qa survey | regress <csv> [write] | bench [limit] | alias\n");
    return 2;
}
