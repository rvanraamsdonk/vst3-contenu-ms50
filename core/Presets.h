// Factory programs: the setting charts of the owner's manual (section 6), entered as printed, and a
// basic patch so that a new instance sounds. Knob values are the chart's numbers (0 to 10).
#pragma once

#include "Ms50Engine.h"

#include <initializer_list>
#include <utility>
#include <vector>

namespace ms50
{
struct Preset
{
    const char* name = "";
    const char* group = "";     // heading in the preset list
    const char* source = "";    // manual page, or "Contenu"
    Params params;
    Patch patch;
};

namespace presets
{
struct K { int knob; float value; };   // value as on the panel, 0..10

inline Preset make (const char* name, const char* group, const char* source, int scale,
                    std::initializer_list<K> knobs,
                    std::initializer_list<std::pair<const char*, const char*>> cables)
{
    Preset p;
    p.name = name; p.group = group; p.source = source;
    p.params.scale = scale;
    // a chart leaves unused knobs blank: they rest at 0, the pitch and the voltage supply at their centre
    for (int i = 0; i < kNumKnobs; ++i) p.params.knob[i] = 0.0f;
    p.params.knob[kVcoPitch] = 0.5f; p.params.knob[kVsVolts] = 0.5f;
    for (const auto& k : knobs) p.params.knob[k.knob] = k.value / 10.0f;
    int colour = 0;
    for (const auto& c : cables)
    {
        const int a = jackFromId (c.first), b = jackFromId (c.second);
        if (a >= 0 && b >= 0) p.patch.add (a, b, colour++ % 5);
    }
    return p;
}
} // namespace presets

inline constexpr int kScale32 = 0, kScale16 = 1, kScale8 = 2, kScale4 = 3;

const std::vector<Preset>& factoryPresets();

} // namespace ms50
