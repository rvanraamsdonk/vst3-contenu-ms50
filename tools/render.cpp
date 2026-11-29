// Offline renderer.
//   render <out.wav> [program number, from 1] [seconds] [sample rate]
//   render --scan            every factory program: peak and level of the QA phrase
#include "Phrase.h"

#include <cstdlib>
#include <cstring>

int main (int argc, char** argv)
{
    const auto& presets = ms50::factoryPresets();
    if (argc > 1 && std::strcmp (argv[1], "--scan") == 0)
    {
        for (size_t i = 0; i < presets.size(); ++i)
        {
            const auto x = tools::renderProgram (presets[i], 48000.0);
            std::printf ("%2d  %-22s peak %6.1f dBFS  rms %6.1f dB  cables %d\n", (int) i + 1, presets[i].name,
                         tools::peakDb (x), tools::rmsDb (x, 0, x.size()), presets[i].patch.count);
        }
        return 0;
    }
    if (argc < 2) { std::printf ("usage: render <out.wav> [program] [seconds] [rate] | render --scan\n"); return 2; }
    const int program = argc > 2 ? std::atoi (argv[2]) : 1;
    const double seconds = argc > 3 ? std::atof (argv[3]) : 4.0;
    const double fs = argc > 4 ? std::atof (argv[4]) : 48000.0;
    if (program < 1 || program > (int) presets.size()) { std::printf ("no program %d\n", program); return 2; }
    const auto x = tools::renderProgram (presets[(size_t) program - 1], fs, seconds, true);
    if (! tools::writeWav (argv[1], x, fs)) { std::printf ("cannot write %s\n", argv[1]); return 1; }
    std::printf ("%s: %s, peak %.1f dBFS\n", argv[1], presets[(size_t) program - 1].name, tools::peakDb (x));
    return 0;
}
