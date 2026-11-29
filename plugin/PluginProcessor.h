#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include <bitset>

#include "../core/Presets.h"

namespace ids
{
    // The panel's knobs, in the order of ms50::Knob.
    inline constexpr const char* knob[ms50::kNumKnobs] = {
        "vcoPitch", "vcoPw", "vcoFmA", "vcoFmB", "vcfCutoff", "vcfPeak", "vcfFcm", "vcaLowCut", "vcaIntensity",
        "eg1Attack", "eg1Decay", "eg1Sustain", "eg1Release", "eg2Hold", "eg2Delay", "eg2Attack", "eg2Release",
        "mgFreq", "mgPw", "mgFm", "addCh1", "addCh2", "addCh3", "vsVolts", "itgTime", "shClock", "aampLevel", "hpLevel" };
    inline constexpr const char* scale = "vcoScale";
    inline constexpr const char* trig = "trigSwitch";
    // settings sheet, this program
    inline constexpr const char* keysTrig = "keysPressTrig";
    // settings sheet, instrument: saved with the project, not in programs
    inline constexpr const char* volume = "volume";
    inline constexpr const char* bendRange = "bendRange";
    inline constexpr const char* tune = "masterTune";
    inline constexpr const char* drift = "drift";
    inline constexpr const char* priority = "notePriority";
    inline constexpr const char* retrigger = "retrigger";
    // for the host's automation and modulators: added to what MIDI sends
    inline constexpr const char* wheel = "modWheel";
    inline constexpr const char* bend = "pitchBend";
    inline bool isInstrumentSetting (const juce::String& id)
    {
        return id == volume || id == bendRange || id == tune || id == drift || id == priority || id == retrigger || id == wheel || id == bend;
    }
}

class Ms50Processor : public juce::AudioProcessor, private juce::VST3ClientExtensions
{
public:
    // The input bus is a side-chain (VST3 aux bus), not a main input: only then does Cubase show the side-chain key.
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return this; }
    bool getPluginHasMainInput() const override { return false; }

    static constexpr int stateVersion = 1;

    Ms50Processor();
    ~Ms50Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "MS-50"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 30.0; }   // the longest release: 2M into 6.8 uF

    int getNumPrograms() override { return (int) ms50::factoryPresets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- Cables. The editor works on a copy and hands the whole patch back.
    ms50::Patch getPatch() const;
    void setPatch (const ms50::Patch&, bool undoable = true);
    bool canUndoPatch() const { return ! undoStack.empty(); }
    void undoPatch();
    // Cables from the side-chain jacks for an SQ-10 on another track; only into free jacks, one undo step.
    void patchForSq10 (bool threeChannels);
    static juce::String patchToString (const ms50::Patch&);
    static ms50::Patch patchFromString (const juce::String&);
    std::atomic<int> patchSerial { 0 };            // counts changes, so an open editor follows them

    // ---- Your own programs: one small file each in the user's application data folder.
    static juce::File dataFolder();
    static juce::File userPresetFolder();
    static juce::StringArray userPresetNames();
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::String currentUserPreset;                // empty while a factory program is selected

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

    // For the editor: lamps (bit 0 EG-1, 1 EG-2, 2 MG, 3 clock, 4 peak, 5 audio trigger), meter, MIDI lamp
    std::atomic<int> lamps { 0 };
    std::atomic<float> meterVolts { 0.0f };
    std::atomic<int> midiActivity { 0 };
    std::atomic<int> editorWidth { 1240 };
    std::atomic<bool> showKeyboard { false };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static BusesProperties buses();
    ms50::Params readParams() const;
    void handleMidi (const juce::MidiMessage&);
    void applyPreset (const ms50::Preset&);

    ms50::Engine engine;
    std::vector<float> mono, ext, extTrig, extB, extC;
    int currentProgram = 0;

    juce::SpinLock patchLock;
    ms50::Patch patch;                             // guarded by patchLock
    std::atomic<bool> patchChanged { true };
    std::vector<ms50::Patch> undoStack;            // message thread

    std::atomic<float>* rawKnob[ms50::kNumKnobs] = {};
    std::atomic<float>* rawScale = nullptr, *rawTrig = nullptr, *rawKeysTrig = nullptr, *rawVolume = nullptr, *rawBendRange = nullptr, *rawWheel = nullptr, *rawBend = nullptr,
                       *rawTune = nullptr, *rawDrift = nullptr, *rawPriority = nullptr, *rawRetrigger = nullptr;
    float midiBend = 0.0f, midiWheel = 0.0f;       // audio thread
    bool sustainDown = false;
    std::bitset<128> keyDown, keySustained;
    juce::SmoothedValue<float> gain;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Ms50Processor)
};
