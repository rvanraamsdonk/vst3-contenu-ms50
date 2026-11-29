// Shared by the offline tools: play a fixed phrase through a factory program, write a WAVE file.
#pragma once
#define _CRT_SECURE_NO_WARNINGS 1

#include "../core/Presets.h"

#include <cstdio>
#include <string>
#include <vector>

namespace tools
{
struct Note { double on, off; int note; };

// The QA phrase: C3 held, then a short run, 4 s in all with the release.
inline std::vector<Note> phrase()
{
    return { { 0.0, 1.2, 48 }, { 1.4, 1.7, 55 }, { 1.7, 2.0, 60 }, { 2.0, 2.3, 64 }, { 2.3, 3.0, 72 } };
}

inline std::vector<float> renderProgram (const ms50::Preset& preset, double fs, double seconds = 4.0, bool drift = false,
                                         const std::vector<Note>& notes = phrase())
{
    ms50::Engine e;
    ms50::Params p = preset.params;
    if (! drift) p.drift = 0.0f;
    e.setParams (p); e.prepare (fs); e.setPatch (preset.patch);
    const int n = (int) (seconds * fs);
    // as in a host: the TRIG SWITCH is held by the keys only where the program says so
    std::vector<float> out ((size_t) n), ext, trig, extB, extC;
    if (preset.patch.plugged (ms50::jExtTrig))
    {
        // an SQ-10 on another track: pitch, trigger (ground while a note sounds), B rising, C at +4 V; 0.25 per volt
        ext.assign ((size_t) n, 0.0f); trig.assign ((size_t) n, 1.25f); extB.assign ((size_t) n, 0.0f); extC.assign ((size_t) n, 1.0f);
        for (const auto& nt : notes)
            for (int i = (int) (nt.on * fs); i < n; ++i)
            {
                ext[(size_t) i] = (float) (0.25 * (nt.note - 60) / 12.0);
                if (i < (int) (nt.off * fs)) trig[(size_t) i] = 0.0f;
            }
        for (int i = 0; i < n; ++i) extB[(size_t) i] = (float) (0.25 * 3.0 * i / n);
    }
    else if (preset.patch.plugged (ms50::jExtOut))
    {
        // a plucked string at every note into the audio input, for the programs that process an outside signal
        ext.assign ((size_t) n, 0.0f);
        for (const auto& nt : notes)
            for (int i = (int) (nt.on * fs); i < n; ++i)
            {
                const double t = i / fs - nt.on, f = 440.0 * std::exp2 ((nt.note - 69) / 12.0);
                if (t > 1.5) break;
                ext[(size_t) i] += (float) (0.25 * std::exp (-t / 0.25) * (2.0 * (t * f - std::floor (t * f + 0.5))));
            }
    }
    const int block = 64;
    for (int pos = 0; pos < n; pos += block)
    {
        const double t0 = pos / fs, t1 = (pos + block) / fs;
        for (const auto& nt : notes)
        {
            if (nt.off >= t0 && nt.off < t1) e.noteOff (nt.note);
            if (nt.on >= t0 && nt.on < t1) e.noteOn (nt.note);
        }
        const auto at = [pos] (std::vector<float>& v) { return v.empty() ? nullptr : v.data() + pos; };
        e.process (at (ext), at (trig), at (extB), at (extC), out.data() + pos, std::min (block, n - pos));
    }
    return out;
}

inline bool writeWav (const std::string& path, const std::vector<float>& x, double fs)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) return false;
    const std::uint32_t rate = (std::uint32_t) fs, bytes = (std::uint32_t) x.size() * 2;
    auto u32 = [f] (std::uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto u16 = [f] (std::uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (1); u32 (rate); u32 (rate * 2); u16 (2); u16 (16);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    for (float v : x)
    {
        const double c = v < -1.0f ? -1.0 : (v > 1.0f ? 1.0 : v);
        const std::int16_t s = (std::int16_t) std::lrint (c * 32767.0);
        std::fwrite (&s, 2, 1, f);
    }
    std::fclose (f);
    return true;
}

inline double rmsDb (const std::vector<float>& x, size_t from, size_t to)
{
    double s = 0; for (size_t i = from; i < to && i < x.size(); ++i) s += (double) x[i] * x[i];
    return 10.0 * std::log10 (std::max (1e-12, s / (double) std::max<size_t> (1, to - from)));
}
inline double peakDb (const std::vector<float>& x)
{
    double m = 0; for (float v : x) m = std::max (m, (double) std::fabs (v));
    return 20.0 * std::log10 (std::max (1e-12, m));
}
} // namespace tools
