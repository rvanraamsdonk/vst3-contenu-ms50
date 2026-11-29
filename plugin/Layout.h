// Where everything sits on the front panel. Positions are pixel positions measured in a straight front photo
// of a unit (1800 x 1304; a third-party picture, not in the repository); the editor converts them to its own units. The photo looks
// slightly down on the panel, which makes the top 1.4% narrower than the jack rows: toPanel() takes that out.
#pragma once

#include "../core/Ms50Engine.h"

namespace layout
{
inline constexpr float kPhotoLeft = 172.0f, kPhotoRight = 1627.0f, kPhotoTop = 350.0f, kPhotoBottom = 835.0f;
inline constexpr int kBaseWidth = 1240;
inline constexpr float kScale = (float) kBaseWidth / (kPhotoRight - kPhotoLeft);   // editor units per photo pixel
inline constexpr int kBarHeight = 40;
inline constexpr int kFaceHeight = 413;      // (835 - 350) * kScale
inline constexpr int kJunctionHeight = 96;   // the sloping strip with the junctions
inline constexpr int kInterfaceHeight = 58;  // keyboard interface (not on the MS-50)
inline constexpr int kKeysHeight = 96;
inline constexpr float kJunctionPhotoY = 902.0f;

struct Point { float x, y; };

inline Point toPanel (float px, float py)
{
    if (py > kPhotoBottom)   // the junction strip: its own height, positions across as measured
        return { (px - kPhotoLeft) * kScale, (float) (kBarHeight + kFaceHeight) + (float) kJunctionHeight * 0.5f };
    const float x = 900.0f + (px - 900.0f) * (1.0f + 0.014f * (800.0f - py) / 410.0f);
    return { (x - kPhotoLeft) * kScale, (float) kBarHeight + (py - kPhotoTop) * kScale };
}

// ---- Knobs
enum KnobStyle { numbered, bipolar, plain };
struct KnobPos { int knob; float px, py; bool large; KnobStyle style; };

inline constexpr KnobPos knobs[ms50::kNumKnobs] = {
    { ms50::kVcoPitch, 244.0f, 562.5f, false, bipolar }, { ms50::kVcoPw, 337.5f, 561.0f, false, plain },
    { ms50::kVcoFmA, 244.0f, 640.0f, false, numbered }, { ms50::kVcoFmB, 337.5f, 640.0f, false, numbered },
    { ms50::kVcfCutoff, 432.5f, 467.5f, true, numbered }, { ms50::kVcfPeak, 431.5f, 560.0f, false, numbered },
    { ms50::kVcfFcm, 430.0f, 640.0f, false, numbered },
    { ms50::kVcaLowCut, 535.0f, 560.0f, false, numbered }, { ms50::kVcaIntensity, 533.5f, 640.0f, false, numbered },
    { ms50::kEg1Attack, 635.0f, 422.5f, false, numbered }, { ms50::kEg1Decay, 635.0f, 502.5f, false, numbered },
    { ms50::kEg1Sustain, 634.0f, 580.0f, false, numbered }, { ms50::kEg1Release, 632.5f, 660.0f, false, numbered },
    { ms50::kEg2Hold, 732.5f, 422.5f, false, numbered }, { ms50::kEg2Delay, 732.5f, 502.5f, false, numbered },
    { ms50::kEg2Attack, 731.5f, 580.0f, false, numbered }, { ms50::kEg2Release, 730.0f, 660.0f, false, numbered },
    { ms50::kMgFreq, 852.5f, 467.5f, true, numbered }, { ms50::kMgPw, 852.5f, 562.5f, false, plain },
    { ms50::kMgFm, 851.5f, 640.0f, false, numbered },
    { ms50::kAddCh1, 974.0f, 467.5f, false, numbered }, { ms50::kAddCh2, 974.0f, 555.0f, false, numbered },
    { ms50::kAddCh3, 974.0f, 640.0f, false, numbered },
    { ms50::kVsVolts, 1072.5f, 442.5f, true, bipolar }, { ms50::kItgTime, 1172.5f, 442.5f, true, numbered },
    { ms50::kShClock, 1276.0f, 640.0f, false, numbered }, { ms50::kAampLevel, 1468.5f, 640.0f, false, numbered },
    { ms50::kHpLevel, 1562.5f, 640.0f, false, numbered },
};
inline constexpr float kScaleKnobX = 287.5f, kScaleKnobY = 465.0f;
inline constexpr float kSmallKnobRadius = 19.5f, kLargeKnobRadius = 28.0f, kJackRadius = 16.5f;

// ---- Jacks. The label sits above the jack; `range` is the small print under the lower row.
enum Glyph { none, tri, sawDown, sawUp, pulse, env1, env2, env3, gnd, clockPulse, pinkWave, whiteWave };
struct JackPos { int jack; float px, py; const char* label; Glyph glyph; const char* range; Glyph rangeGlyph; };

inline constexpr float kRowA = 742.0f, kRowB = 796.0f;
inline constexpr JackPos jacks[] = {
    { ms50::jVcoHzV, 214.0f, kRowA, "Hz/V", none, nullptr, none }, { ms50::jVcoTri, 261.5f, kRowA, nullptr, tri, nullptr, none },
    { ms50::jVcoSaw, 308.5f, kRowA, nullptr, sawDown, nullptr, none }, { ms50::jVcoPulse, 355.0f, kRowA, nullptr, pulse, nullptr, none },
    { ms50::jVcoOctV, 211.5f, kRowB, "OCT/V", none, "-5V~+5V", none }, { ms50::jVcoFreqA, 260.0f, kRowB, "FREQ A", none, "-5V~+5V", none },
    { ms50::jVcoFreqB, 307.5f, kRowB, "FREQ B", none, "-5V~+5V", none }, { ms50::jVcoPwm, 354.0f, kRowB, "PWM", none, "-5V~+5V", none },
    { ms50::jVcfOut, 451.5f, kRowA, "SIG OUT", none, nullptr, none },
    { ms50::jVcfIn, 401.5f, kRowB, "SIG IN", none, "3VPP MAX", none }, { ms50::jVcfFcm, 451.5f, kRowB, "CUTOFF FREQ", none, "-5V~+5V", none },
    { ms50::jVcaOut, 555.0f, kRowA, "SIG OUT", none, nullptr, none },
    { ms50::jVcaIn, 505.0f, kRowB, "SIG IN", none, "3VPP MAX", none }, { ms50::jVcaCv, 555.0f, kRowB, "CONTROL IN", none, "0V~+5V", none },
    { ms50::jEg1Out1, 607.5f, kRowA, nullptr, env1, nullptr, none }, { ms50::jEg1Out2, 656.5f, kRowA, nullptr, env2, nullptr, none },
    { ms50::jEg1Trig, 607.5f, kRowB, "TRIG IN", none, nullptr, gnd }, { ms50::jEg1Out3, 656.5f, kRowB, nullptr, env3, nullptr, none },
    { ms50::jEg2Out1, 705.0f, kRowA, nullptr, env1, nullptr, none }, { ms50::jEg2Out2, 754.0f, kRowA, nullptr, env2, nullptr, none },
    { ms50::jEg2Trig, 705.0f, kRowB, "TRIG IN", none, nullptr, gnd }, { ms50::jEg2DelayTrig, 754.0f, kRowB, "DELAY TRIG OUT", none, nullptr, gnd },
    { ms50::jMgTri, 802.5f, kRowA, nullptr, tri, nullptr, none }, { ms50::jMgSawDown, 850.0f, kRowA, nullptr, sawDown, nullptr, none },
    { ms50::jMgSawUp, 900.0f, kRowA, nullptr, sawUp, nullptr, none },
    { ms50::jMgFreq, 802.5f, kRowB, "FREQ", none, "-5V~+5V", none }, { ms50::jMgPwm, 850.0f, kRowB, "PWM", none, "-5V~+5V", none },
    { ms50::jMgPulse, 900.0f, kRowB, nullptr, pulse, nullptr, none },
    { ms50::jAddIn1, 950.0f, kRowA, "CH-1 IN", none, nullptr, none }, { ms50::jAddOut, 999.0f, kRowA, "OUT", none, nullptr, none },
    { ms50::jAddIn2, 950.0f, kRowB, "CH-2 IN", none, nullptr, none }, { ms50::jAddIn3, 999.0f, kRowB, "CH-3 IN", none, nullptr, none },
    { ms50::jMvcaOut, 1099.0f, kRowA, "OUT", none, nullptr, none },
    { ms50::jMvcaCv, 1050.0f, kRowB, "CONTROL IN", none, "0V~+5V", none }, { ms50::jMvcaIn, 1099.0f, kRowB, "IN", none, "-5V~+5V", none },
    { ms50::jRmOut, 1202.5f, kRowA, "OUT", none, nullptr, none },
    { ms50::jRmA, 1153.5f, kRowB, "A IN", none, "3VPP MAX", none }, { ms50::jRmB, 1202.5f, kRowB, "B IN", none, "3VPP MAX", none },
    { ms50::jShClockOut, 1254.0f, kRowA, "CLOCK OUT", none, nullptr, none }, { ms50::jShOut, 1302.5f, kRowA, "OUT", none, nullptr, none },
    { ms50::jShIn, 1254.0f, kRowB, "IN", none, "-5V~+5V", none }, { ms50::jShClockIn, 1302.5f, kRowB, "EXT CLOCK IN", none, nullptr, gnd },
    { ms50::jDiv4, 1399.0f, kRowA, "\xc3\xb7" "4", none, nullptr, none },
    { ms50::jDivIn, 1351.5f, kRowB, "IN", none, nullptr, gnd }, { ms50::jDiv2, 1399.0f, kRowB, "\xc3\xb7" "2", none, nullptr, gnd },
    { ms50::jAampTrig, 1447.5f, kRowA, "TRIG OUT", none, nullptr, none }, { ms50::jAampEnv, 1496.5f, kRowA, "ENV OUT", none, nullptr, none },
    { ms50::jAampIn, 1447.5f, kRowB, "IN", none, "3VPP MAX", none }, { ms50::jAampOut, 1496.5f, kRowB, "OUT", none, nullptr, none },
    { ms50::jHpIn, 1545.0f, kRowB, "IN", none, "3VPP MAX", none },
    { ms50::jVsOut, 1073.5f, 520.0f, "OUT", none, nullptr, none },
    { ms50::jItgIn, 1151.5f, 520.0f, "IN", none, nullptr, none }, { ms50::jItgOut, 1199.0f, 520.0f, "OUT", none, nullptr, none },
    { ms50::jVmAc, 1250.0f, 442.5f, "AC IN", none, nullptr, none }, { ms50::jVmDc, 1250.0f, 520.0f, "DC IN", none, nullptr, none },
    { ms50::jTrigSwOut, 1489.0f, 444.0f, "OUT", none, nullptr, gnd },
    { ms50::jInvIn, 1066.5f, 600.0f, "IN", none, nullptr, none }, { ms50::jInvOut, 1185.0f, 600.0f, "OUT", none, nullptr, none },
    { ms50::jNoisePink, 1349.0f, 647.5f, "PINK", pinkWave, nullptr, none }, { ms50::jNoiseWhite, 1397.5f, 647.5f, "WHITE", whiteWave, nullptr, none },
};
inline constexpr float kHpOutX = 1590.0f;   // the headphone socket: drawn, not patched
inline constexpr float junctionX[18] = { 218, 268, 316, 368, 417, 465, 518, 568, 617, 667, 713, 762, 817, 865, 913, 967, 1017, 1064 };

// ---- Lamps (red), the meter and the trigger button
struct LampPos { float px, py; };
inline constexpr LampPos lampEg1 { 672.5f, 394.0f }, lampEg2 { 770.0f, 394.0f }, lampMg { 852.5f, 394.0f },
                         lampClock { 1276.0f, 586.0f }, lampPeak { 1467.5f, 587.5f }, lampTrig { 1447.5f, 704.0f };
inline constexpr float kMeterL = 1280.0f, kMeterT = 400.0f, kMeterR = 1440.0f, kMeterB = 492.5f;
inline constexpr float kButtonL = 1532.5f, kButtonT = 421.5f, kButtonR = 1581.0f, kButtonB = 469.0f;

// ---- Keyboard interface strip (editor units from the left edge)
struct InterfaceJack { int jack; float x; const char* label; };
inline constexpr InterfaceJack interfaceJacks[] = {
    { ms50::jKbdHzV, 178.0f, "KBD CV Hz/V" }, { ms50::jKbdOctV, 300.0f, "KBD CV OCT/V" }, { ms50::jKbdTrig, 422.0f, "KBD TRIG" },
    { ms50::jKbdWheel, 544.0f, "MOD WHEEL" }, { ms50::jExtOut, 678.0f, "EXT IN" }, { ms50::jExtTrig, 790.0f, "EXT TRIG" },
    { ms50::jExtB, 902.0f, "EXT B" }, { ms50::jExtC, 1014.0f, "EXT C" }, { ms50::jAmpIn, 1140.0f, "AMP" },
};
inline constexpr float kInterfaceRules[] = { 652.0f, 1118.0f };

inline Point jackCentre (int jack)
{
    for (const auto& j : jacks) if (j.jack == jack) return toPanel (j.px, j.py);
    if (ms50::isJunction (jack)) return toPanel (junctionX[jack - ms50::jJunction0], kJunctionPhotoY);
    for (const auto& j : interfaceJacks)
        if (j.jack == jack) return { j.x, (float) (kBarHeight + kFaceHeight + kJunctionHeight) + (float) kInterfaceHeight * 0.5f + 5.0f };
    return { -100.0f, -100.0f };
}
} // namespace layout
