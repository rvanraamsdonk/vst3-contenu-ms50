#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;
using FloatParam = juce::AudioParameterFloat;
using Attr = juce::AudioParameterFloatAttributes;
using ms50::detail::taperA;

juce::String seconds (double s)
{
    return s < 1.0 ? juce::String (s * 1000.0, s < 0.1 ? 1 : 0) + " ms" : juce::String (s, 2) + " s";
}
juce::String hertz (double hz)
{
    return hz < 10.0 ? juce::String (hz, 2) + " Hz" : hz < 1000.0 ? juce::String (hz, 1) + " Hz" : juce::String (hz / 1000.0, 2) + " kHz";
}

struct KnobInfo { const char* name; std::function<juce::String (float)> text; };

// The number on the panel, and what it comes to in the circuit.
juce::String panel (float v) { return juce::String (v * 10.0f, 1); }

KnobInfo knobInfo (int k)
{
    using namespace ms50;
    auto with = [] (std::function<juce::String (float)> f) { return [f] (float v) { return panel (v) + "  " + f (v); }; };
    switch (k)
    {
        case kVcoPitch:     return { "VCO Pitch", [] (float v) { return juce::String (juce::roundToInt ((v - 0.5f) * 1200.0f)) + " cents"; } };
        case kVcoPw:        return { "VCO PW/PWM", nullptr };
        case kVcoFmA:       return { "VCO Freq Modulation A", nullptr };
        case kVcoFmB:       return { "VCO Freq Modulation B", nullptr };
        case kVcfCutoff:    return { "VCF Cutoff Frequency", with ([] (float v) { return hertz (Engine::kVcfCentreHz * std::exp2 ((v - 0.5) * Engine::kVcfKnobOctaves)); }) };
        case kVcfPeak:      return { "VCF Peak", nullptr };
        case kVcfFcm:       return { "VCF Cutoff Frequency Modulation", nullptr };
        case kVcaLowCut:    return { "VCA Low-Cut Filter", with ([] (float v) { return hertz (1.0 / (6.283185307 * 6.8e-9 * (4.7e3 + 1e6 * taperA (1.0 - v)))); }) };
        case kVcaIntensity: return { "VCA Intensity", nullptr };
        case kEg1Attack:    return { "EG-1 Attack Time", with ([] (float v) { return seconds (0.82 * (720.0 + 2e6 * taperA (v)) * 6.8e-6); }) };
        case kEg1Decay:     return { "EG-1 Decay Time", with ([] (float v) { return seconds (2.3 * (1250.0 + 1e6 * taperA (v)) * 6.8e-6); }) };
        case kEg1Sustain:   return { "EG-1 Sustain Level", nullptr };
        case kEg1Release:   return { "EG-1 Release Time", with ([] (float v) { return seconds (2.3 * (720.0 + 1e6 * taperA (v)) * 6.8e-6); }) };
        case kEg2Hold:      return { "EG-2 Hold Time", with ([] (float v) { return seconds (0.693 * 2e6 * taperA (v) * 10e-6); }) };
        case kEg2Delay:     return { "EG-2 Delay Time", with ([] (float v) { return seconds (0.693 * 2e6 * taperA (v) * 10e-6); }) };
        case kEg2Attack:    return { "EG-2 Attack Time", with ([] (float v) { return seconds (2.3 * (720.0 + 2e6 * taperA (v)) * 3.3e-6); }) };
        case kEg2Release:   return { "EG-2 Release Time", with ([] (float v) { return seconds (2.3 * (720.0 + 2e6 * taperA (v)) * 3.3e-6); }) };
        case kMgFreq:       return { "MG Frequency", with ([] (float v) { return hertz (0.1 * std::pow (250.0, (double) v)); }) };
        case kMgPw:         return { "MG PW/PWM", nullptr };
        case kMgFm:         return { "MG Freq Modulation", nullptr };
        case kAddCh1:       return { "Adding Amp CH-1 Level", nullptr };
        case kAddCh2:       return { "Adding Amp CH-2 Level", nullptr };
        case kAddCh3:       return { "Adding Amp CH-3 Level", nullptr };
        case kVsVolts:      return { "Voltage Supply", [] (float v) { return juce::String ((v - 0.5f) * 10.0f, 2) + " V"; } };
        case kItgTime:      return { "Integrator Time Constant", with ([] (float v) { return seconds ((100.0 + 2e6 * taperA (v)) * 1e-6); }) };
        case kShClock:      return { "S/H Clock", with ([] (float v) { return hertz (1.44 / ((4.7e3 + 2.0 * (2.2e3 + 1e6 * taperA (1.0 - v))) * 4.7e-6)); }) };
        case kAampLevel:    return { "Audio Amp Level", nullptr };
        default:            return { "Headphone Amp Level", nullptr };
    }
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout Ms50Processor::createLayout()
{
    const ms50::Params d;
    Layout l;
    for (int k = 0; k < ms50::kNumKnobs; ++k)
    {
        auto info = knobInfo (k);
        auto text = info.text != nullptr ? info.text : std::function<juce::String (float)> (panel);
        l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::knob[k], 1 }, info.name, juce::NormalisableRange<float> (0.0f, 1.0f), d.knob[k],
                                             Attr().withStringFromValueFunction ([text] (float v, int) { return text (v); })));
    }
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::scale, 1 }, "VCO Scale", juce::StringArray { "32'", "16'", "8'", "4'" }, d.scale));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::trig, 1 }, "Trig Switch", false));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::keysTrig, 1 }, "Keys Press Trig Switch", false));

    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::volume, 1 }, "Volume", juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                         Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })));
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::bendRange, 1 }, "Bend Range", juce::NormalisableRange<float> (0.0f, 24.0f, 1.0f), d.bendRange,
                                         Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " st"; })));
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::tune, 1 }, "Master Tune", juce::NormalisableRange<float> (-100.0f, 100.0f, 1.0f), 0.0f,
                                         Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " cents"; })));
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::drift, 1 }, "Drift", juce::NormalisableRange<float> (0.0f, 1.0f), d.drift,
                                         Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; })));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { ids::priority, 1 }, "Note Priority", juce::StringArray { "Last", "Highest", "Lowest" }, 0));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::retrigger, 1 }, "Retrigger", true));
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::wheel, 2 }, "Mod Wheel", juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f,
                                         Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (5.0f * v, 2) + " V"; })));
    l.add (std::make_unique<FloatParam> (juce::ParameterID { ids::bend, 2 }, "Pitch Bend", juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
                                         Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; })));
    return l;
}

juce::AudioProcessor::BusesProperties Ms50Processor::buses()
{
    auto b = BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true);
    // Side-chain: left to EXT IN, right to EXT TRIG (an SQ-10 on another track plays the MS-50); the second
    // side-chain to EXT B and EXT C (the SQ-10's Out 2: channels B and C). An Audio Unit instrument takes no input.
    if (juce::PluginHostType::getPluginLoadedAs() != juce::AudioProcessor::wrapperType_AudioUnit)
        b = b.withInput ("Side-Chain", juce::AudioChannelSet::stereo(), false).withInput ("Side-Chain 2", juce::AudioChannelSet::stereo(), false);
    return b;
}

Ms50Processor::Ms50Processor()
    : AudioProcessor (buses()), apvts (*this, nullptr, "state", createLayout())
{
    for (int k = 0; k < ms50::kNumKnobs; ++k) rawKnob[k] = apvts.getRawParameterValue (ids::knob[k]);
    rawScale = apvts.getRawParameterValue (ids::scale);
    rawTrig = apvts.getRawParameterValue (ids::trig);
    rawKeysTrig = apvts.getRawParameterValue (ids::keysTrig);
    rawVolume = apvts.getRawParameterValue (ids::volume);
    rawBendRange = apvts.getRawParameterValue (ids::bendRange);
    rawTune = apvts.getRawParameterValue (ids::tune);
    rawDrift = apvts.getRawParameterValue (ids::drift);
    rawPriority = apvts.getRawParameterValue (ids::priority);
    rawRetrigger = apvts.getRawParameterValue (ids::retrigger);
    rawWheel = apvts.getRawParameterValue (ids::wheel);
    rawBend = apvts.getRawParameterValue (ids::bend);
    applyPreset (ms50::factoryPresets().front());
    undoStack.clear();
}

ms50::Params Ms50Processor::readParams() const
{
    auto f = [] (const std::atomic<float>* p) { return p->load (std::memory_order_relaxed); };
    ms50::Params p;
    for (int k = 0; k < ms50::kNumKnobs; ++k) p.knob[k] = juce::jlimit (0.0f, 1.0f, f (rawKnob[k]));
    p.scale = juce::jlimit (0, 3, juce::roundToInt (f (rawScale)));
    p.trigButton = f (rawTrig) > 0.5f;
    p.notesPressTrig = f (rawKeysTrig) > 0.5f;
    p.pitchBend = juce::jlimit (-1.0f, 1.0f, midiBend + f (rawBend));
    p.wheel = juce::jlimit (0.0f, 1.0f, midiWheel + f (rawWheel));
    p.bendRange = f (rawBendRange);
    p.masterTune = f (rawTune);
    p.drift = f (rawDrift);
    p.priority = juce::jlimit (0, 2, juce::roundToInt (f (rawPriority)));
    p.retrigger = f (rawRetrigger) > 0.5f;
    return p;
}

void Ms50Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate);
    { const juce::SpinLock::ScopedLockType lock (patchLock); engine.setPatch (patch); patchChanged.store (false); }
    mono.assign ((size_t) juce::jmax (16, samplesPerBlock), 0.0f);
    ext.assign (mono.size(), 0.0f);
    extTrig.assign (mono.size(), 0.0f);
    extB.assign (mono.size(), 0.0f);
    extC.assign (mono.size(), 0.0f);
    keyboardState.reset();
    keyDown.reset(); keySustained.reset(); sustainDown = false;
    gain.reset (sampleRate, 0.02);
    gain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (rawVolume->load()));
}

bool Ms50Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    for (const auto& in : layouts.inputBuses)
        if (! in.isDisabled() && in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

// A note-off releases the key its note-on pressed; the pedal holds keys down until it comes up.
void Ms50Processor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        const int n = m.getNoteNumber();
        keyDown.set ((size_t) n); keySustained.reset ((size_t) n);
        engine.noteOn (n, m.getFloatVelocity());
        midiActivity.fetch_add (1, std::memory_order_relaxed);
    }
    else if (m.isNoteOff())
    {
        const int n = m.getNoteNumber();
        if (! keyDown.test ((size_t) n)) return;
        keyDown.reset ((size_t) n);
        if (sustainDown) keySustained.set ((size_t) n); else engine.noteOff (n);
    }
    else if (m.isPitchWheel()) midiBend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), v = m.getControllerValue();
        if (cc == 1) midiWheel = (float) v / 127.0f;
        else if (cc == 64)
        {
            sustainDown = v >= 64;
            if (! sustainDown)
                for (int n = 0; n < 128; ++n)
                    if (keySustained.test ((size_t) n)) { keySustained.reset ((size_t) n); engine.noteOff (n); }
        }
        else if (cc == 120 || cc == 123)
        {
            engine.allNotesOff(); keyDown.reset(); keySustained.reset();
        }
    }
}

void Ms50Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0) return;
    // The host may hand over more than it announced; the buffers were sized on the message thread for the usual case.
    if ((int) mono.size() < numSamples) { mono.resize ((size_t) numSamples); ext.resize ((size_t) numSamples); extTrig.resize ((size_t) numSamples); extB.resize ((size_t) numSamples); extC.resize ((size_t) numSamples); }

    if (patchChanged.load (std::memory_order_acquire))
    {
        const juce::SpinLock::ScopedTryLockType lock (patchLock);
        if (lock.isLocked()) { engine.setPatch (patch); patchChanged.store (false, std::memory_order_release); }
    }

    // Side-chain: left drives EXT IN (pitch voltage or audio), right drives EXT TRIG; a mono input only EXT IN.
    // Read before the output overwrites the shared buffer.
    const int first = getBusCount (true) > 0 ? getChannelCountOfBus (true, 0) : 0;
    const int second = getBusCount (true) > 1 ? getChannelCountOfBus (true, 1) : 0;
    const bool haveExt = first > 0, haveTrig = first > 1, haveB = second > 0, haveC = second > 1;
    if (haveExt) juce::FloatVectorOperations::copy (ext.data(), buffer.getReadPointer (0), numSamples);
    if (haveTrig) juce::FloatVectorOperations::copy (extTrig.data(), buffer.getReadPointer (1), numSamples);
    if (haveB) juce::FloatVectorOperations::copy (extB.data(), buffer.getReadPointer (first), numSamples);
    if (haveC) juce::FloatVectorOperations::copy (extC.data(), buffer.getReadPointer (first + 1), numSamples);

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    auto render = [this, haveExt, haveTrig, haveB, haveC] (int from, int to)
    {
        if (to > from)
        {
            engine.setParams (readParams());
            engine.process (haveExt ? ext.data() + from : nullptr, haveTrig ? extTrig.data() + from : nullptr,
                            haveB ? extB.data() + from : nullptr, haveC ? extC.data() + from : nullptr, mono.data() + from, to - from);
        }
    };
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, numSamples, meta.samplePosition);
        render (pos, at);
        pos = at;
        handleMidi (meta.getMessage());
    }
    render (pos, numSamples);

    gain.setTargetValue (juce::Decibels::decibelsToGain (rawVolume->load (std::memory_order_relaxed)));
    for (int i = 0; i < numSamples; ++i) mono[(size_t) i] *= gain.getNextValue();

    lamps.store ((engine.lampEg1() ? 1 : 0) | (engine.lampEg2() ? 2 : 0) | (engine.lampMg() ? 4 : 0) | (engine.lampClock() ? 8 : 0)
                 | (engine.lampPeak() ? 16 : 0) | (engine.lampTrig() ? 32 : 0), std::memory_order_relaxed);
    meterVolts.store ((float) engine.meterVolts(), std::memory_order_relaxed);

    for (int ch = 0; ch < getTotalNumOutputChannels(); ++ch)
        buffer.copyFrom (ch, 0, mono.data(), numSamples);
    for (int ch = getTotalNumOutputChannels(); ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
}

//==============================================================================
ms50::Patch Ms50Processor::getPatch() const
{
    const juce::SpinLock::ScopedLockType lock (const_cast<juce::SpinLock&> (patchLock));
    return patch;
}

void Ms50Processor::setPatch (const ms50::Patch& p, bool undoable)
{
    {
        const juce::SpinLock::ScopedLockType lock (patchLock);
        if (patch == p) return;
        if (undoable)
        {
            undoStack.push_back (patch);
            if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
        }
        patch = p;
    }
    patchChanged.store (true, std::memory_order_release);
    patchSerial.fetch_add (1);
}

void Ms50Processor::patchForSq10 (bool threeChannels)
{
    auto p = getPatch();
    static const char* const cable[4][2] = { { "ext.out", "vco.octv" }, { "ext.trig", "eg1.trig" }, { "ext.b", "vcf.fcm" }, { "ext.c", "vca.cv" } };
    for (int i = 0; i < (threeChannels ? 4 : 2); ++i) p.add (ms50::jackFromId (cable[i][0]), ms50::jackFromId (cable[i][1]), i);
    setPatch (p);
}

void Ms50Processor::undoPatch()
{
    if (undoStack.empty()) return;
    const auto p = undoStack.back();
    undoStack.pop_back();
    setPatch (p, false);
}

juce::String Ms50Processor::patchToString (const ms50::Patch& p)
{
    juce::String s;
    for (int i = 0; i < p.count; ++i)
        s << (i > 0 ? ";" : "") << ms50::jackInfo (p.cables[i].a).id << ">" << ms50::jackInfo (p.cables[i].b).id << ":" << (int) p.cables[i].colour;
    return s;
}

ms50::Patch Ms50Processor::patchFromString (const juce::String& s)
{
    ms50::Patch p;
    for (const auto& item : juce::StringArray::fromTokens (s, ";", ""))
    {
        const auto ends = item.upToLastOccurrenceOf (":", false, false);
        const int a = ms50::jackFromId (ends.upToFirstOccurrenceOf (">", false, false).trim().toRawUTF8());
        const int b = ms50::jackFromId (ends.fromFirstOccurrenceOf (">", false, false).trim().toRawUTF8());
        if (a >= 0 && b >= 0) p.add (a, b, juce::jlimit (0, 4, item.fromLastOccurrenceOf (":", false, false).getIntValue()));
    }
    return p;
}

//==============================================================================
const juce::String Ms50Processor::getProgramName (int index)
{
    const auto& presets = ms50::factoryPresets();
    return juce::isPositiveAndBelow (index, (int) presets.size()) ? juce::String (presets[(size_t) index].name) : juce::String();
}

// Sets the panel and the cables. The instrument settings (volume, bend range, tuning, drift, keyboard) stay.
void Ms50Processor::applyPreset (const ms50::Preset& preset)
{
    auto set = [this] (const char* id, float value)
    {
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    };
    for (int k = 0; k < ms50::kNumKnobs; ++k) set (ids::knob[k], preset.params.knob[k]);
    set (ids::scale, (float) preset.params.scale);
    set (ids::trig, 0.0f);
    set (ids::keysTrig, preset.params.notesPressTrig ? 1.0f : 0.0f);
    setPatch (preset.patch);
}

void Ms50Processor::setCurrentProgram (int index)
{
    const auto& presets = ms50::factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size())) return;
    currentProgram = index;
    currentUserPreset.clear();
    applyPreset (presets[(size_t) index]);
}

void Ms50Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", stateVersion, nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("editorWidth", editorWidth.load(), nullptr);
    state.setProperty ("showKeyboard", showKeyboard.load(), nullptr);
    state.setProperty ("userPreset", currentUserPreset, nullptr);
    state.setProperty ("cables", patchToString (getPatch()), nullptr);
    state.setProperty (ids::trig, 0, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void Ms50Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0) return;
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid()) return;
    // stateVersion 1 is the only layout so far; a later version migrates here, oldest first.
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) state.getProperty ("program", 0));
    editorWidth.store (juce::jlimit (600, 3200, (int) state.getProperty ("editorWidth", 1240)));
    showKeyboard.store ((bool) state.getProperty ("showKeyboard", false));
    currentUserPreset = state.getProperty ("userPreset", juce::String()).toString();
    const bool hasCables = state.hasProperty ("cables");
    const auto cables = state.getProperty ("cables", juce::String()).toString();
    apvts.replaceState (state);
    // A switch the host left between its two positions is not moved by replaceState when the saved
    // value is the one the tree already holds: set every parameter from the saved tree itself.
    for (const auto& child : state)
        if (auto* param = apvts.getParameter (child.getProperty ("id").toString()))
        {
            const float v = param->convertTo0to1 ((float) child.getProperty ("value", param->convertFrom0to1 (param->getDefaultValue())));
            if (std::abs (param->getValue() - v) > 1e-6f) param->setValueNotifyingHost (v);
        }
    if (auto* t = apvts.getParameter (ids::trig)) t->setValueNotifyingHost (0.0f);   // a held button is not part of a project
    if (hasCables) setPatch (patchFromString (cables), false);
    undoStack.clear();
}

//==============================================================================
juce::File Ms50Processor::dataFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Contenu").getChildFile ("MS-50");
}
juce::File Ms50Processor::userPresetFolder() { return dataFolder().getChildFile ("Presets"); }

juce::StringArray Ms50Processor::userPresetNames()
{
    juce::StringArray names;
    for (const auto& file : userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.ms50"))
        names.add (file.getFileNameWithoutExtension());
    names.sort (true);
    return names;
}

bool Ms50Processor::saveUserPreset (const juce::String& name)
{
    const auto safe = juce::File::createLegalFileName (name.trim());
    if (safe.isEmpty() || ! userPresetFolder().createDirectory()) return false;
    juce::XmlElement xml ("MS50Preset");
    xml.setAttribute ("version", 1);
    xml.setAttribute ("name", safe);
    xml.setAttribute ("cables", patchToString (getPatch()));
    for (auto* p : getParameters())
        if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (param->paramID != ids::trig && ! ids::isInstrumentSetting (param->paramID))
                xml.setAttribute (param->paramID, (double) param->getValue());
    if (! xml.writeTo (userPresetFolder().getChildFile (safe + ".ms50"))) return false;
    currentUserPreset = safe;
    return true;
}

bool Ms50Processor::loadUserPreset (const juce::String& name)
{
    const auto xml = juce::parseXML (userPresetFolder().getChildFile (name + ".ms50"));
    if (xml == nullptr || ! xml->hasTagName ("MS50Preset")) return false;
    for (auto* p : getParameters())
        if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (param->paramID != ids::trig && ! ids::isInstrumentSetting (param->paramID))
                param->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (float) xml->getDoubleAttribute (param->paramID, param->getDefaultValue())));
    setPatch (patchFromString (xml->getStringAttribute ("cables")));
    currentUserPreset = name;
    return true;
}

bool Ms50Processor::deleteUserPreset (const juce::String& name)
{
    if (currentUserPreset == name) currentUserPreset.clear();
    return userPresetFolder().getChildFile (name + ".ms50").deleteFile();
}

juce::AudioProcessorEditor* Ms50Processor::createEditor() { return new Ms50Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Ms50Processor(); }
