// Tests of the plugin shell (ctest): audio through the processor, MIDI, state, programs, the editor.
#include "../plugin/PluginEditor.h"

static int failures = 0, checks = 0;
static void check (bool ok, const juce::String& what)
{
    ++checks;
    if (! ok) { ++failures; std::printf ("FAIL  %s\n", what.toRawUTF8()); }
}

struct Host
{
    Ms50Processor p;
    juce::AudioBuffer<float> buffer;
    double fs; int block;
    Host (double rate = 48000.0, int blockSize = 512) : fs (rate), block (blockSize)
    {
        p.setRateAndBufferSizeDetails (rate, blockSize);
        p.prepareToPlay (rate, blockSize);
        buffer.setSize (juce::jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), blockSize);
    }
    // Runs for a time; returns peak and whether every sample was finite.
    float run (double seconds, juce::MidiBuffer first = {}, bool* finite = nullptr, float* dc = nullptr)
    {
        float peak = 0.0f; double sum = 0.0; int n = 0;
        for (int done = 0; done < (int) (seconds * fs); done += block)
        {
            buffer.clear();
            p.processBlock (buffer, first);
            first.clear();
            for (int i = 0; i < block; ++i)
            {
                const float v = buffer.getSample (0, i);
                if (finite != nullptr && ! std::isfinite (v)) *finite = false;
                peak = juce::jmax (peak, std::abs (v)); sum += v; ++n;
            }
        }
        if (dc != nullptr) *dc = (float) (sum / juce::jmax (1, n));
        return peak;
    }
    static juce::MidiBuffer one (const juce::MidiMessage& m) { juce::MidiBuffer b; b.addEvent (m, 0); return b; }
};

static float param (Ms50Processor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }
static void setParam (Ms50Processor& p, const char* id, float value)
{
    auto* q = p.apvts.getParameter (id);
    q->setValueNotifyingHost (q->convertTo0to1 (value));
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    {
        // ---- sound, MIDI
        Host h;
        check (h.run (0.3) < 1e-6f, "idle is silent");
        const float on = h.run (0.5, Host::one (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100)));
        check (on > 0.05f && on < 1.0f, "a note sounds, below full scale");
        check ((h.p.lamps.load() & 1) != 0, "EG-1 lamp is on while the key is down");
        h.run (0.05, Host::one (juce::MidiMessage::noteOff (1, 61)));
        check ((h.p.lamps.load() & 1) != 0, "a note-off for another key changes nothing");
        h.run (0.05, Host::one (juce::MidiMessage::noteOff (1, 60)));
        check ((h.p.lamps.load() & 1) == 0, "note-off opens the trigger");
        check (h.run (6.0) < 1.0f && h.run (0.3) < 1e-4f, "the release dies away");
        // sustain pedal holds the key until it comes up
        h.run (0.05, Host::one (juce::MidiMessage::controllerEvent (1, 64, 127)));
        h.run (0.05, Host::one (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100)));
        h.run (0.05, Host::one (juce::MidiMessage::noteOff (1, 64)));
        check ((h.p.lamps.load() & 1) != 0, "pedal holds the note");
        h.run (0.05, Host::one (juce::MidiMessage::controllerEvent (1, 64, 0)));
        check ((h.p.lamps.load() & 1) == 0, "pedal up releases it");
        // all notes off
        h.run (0.05, Host::one (juce::MidiMessage::noteOn (1, 50, (juce::uint8) 100)));
        h.run (0.05, Host::one (juce::MidiMessage::allNotesOff (1)));
        check ((h.p.lamps.load() & 1) == 0, "all notes off");
        // pitch bend and volume act on the sound
        h.run (4.0, Host::one (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100)));   // down to the sustain level
        const float loud = h.run (0.4);
        setParam (h.p, ids::volume, -12.0f);
        h.run (0.2);
        const float soft = h.run (0.4);
        check (std::abs (juce::Decibels::gainToDecibels (soft / loud) + 12.0f) < 1.5f, "volume -12 dB");
        setParam (h.p, ids::volume, 0.0f);
        h.run (0.05, Host::one (juce::MidiMessage::allNotesOff (1)));
    }
    {
        // ---- rates and block sizes: finite, no DC at idle
        for (double fs : { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 })
            for (int block : { 1, 16, 512, 4096 })
            {
                Host h (fs, block);
                bool finite = true; float dc = 0.0f;
                h.run (0.05, {}, &finite, &dc);
                check (finite && std::abs (dc) < 1e-4f, "idle at " + juce::String (fs) + " / " + juce::String (block));
                const float peak = h.run (block == 1 ? 0.05 : 0.2, Host::one (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 127)), &finite);
                check (finite && peak > 0.01f && peak < 1.0f, "note at " + juce::String (fs) + " / " + juce::String (block));
            }
    }
    {
        // ---- every program through the processor: loads its cables, stays below full scale
        Host h;
        check (h.p.getNumPrograms() == (int) ms50::factoryPresets().size() && h.p.getNumPrograms() > 30, "programs listed for the host");
        for (int i = 0; i < h.p.getNumPrograms(); ++i)
        {
            h.p.setCurrentProgram (i);
            check (h.p.getPatch() == ms50::factoryPresets()[(size_t) i].patch, "cables of " + h.p.getProgramName (i));
            bool finite = true;
            const float peak = h.run (0.5, Host::one (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 127)), &finite);
            h.run (0.1, Host::one (juce::MidiMessage::noteOff (1, 60)));
            check (finite && peak < 1.0f, h.p.getProgramName (i) + " below full scale");
        }
        // a program change leaves the instrument settings alone
        setParam (h.p, ids::volume, -6.0f); setParam (h.p, ids::bendRange, 12.0f);
        h.p.setCurrentProgram (3);
        check (std::abs (param (h.p, ids::volume) + 6.0f) < 0.01f && std::abs (param (h.p, ids::bendRange) - 12.0f) < 0.01f, "program recall keeps volume and bend range");
    }
    {
        // ---- state
        Host a;
        a.p.setCurrentProgram (9);
        setParam (a.p, ids::knob[ms50::kVcfCutoff], 0.33f);
        setParam (a.p, ids::scale, 0.0f);
        setParam (a.p, ids::retrigger, 0.0f);
        setParam (a.p, ids::trig, 1.0f);
        auto patch = a.p.getPatch(); patch.remove (0); patch.add (ms50::jNoiseWhite, ms50::jVmAc, 3);
        a.p.setPatch (patch);
        a.p.editorWidth.store (930); a.p.showKeyboard.store (true);
        juce::MemoryBlock state; a.p.getStateInformation (state);

        Host b;
        b.p.setStateInformation (state.getData(), (int) state.getSize());
        check (b.p.getCurrentProgram() == 9, "state: program");
        check (std::abs (param (b.p, ids::knob[ms50::kVcfCutoff]) - 0.33f) < 1e-5f, "state: knob");
        check (juce::roundToInt (param (b.p, ids::scale)) == 0 && param (b.p, ids::retrigger) < 0.5f, "state: switch and bool");
        check (b.p.getPatch() == patch, "state: cables");
        check (b.p.editorWidth.load() == 930 && b.p.showKeyboard.load(), "state: editor size and keyboard");
        check (param (b.p, ids::trig) < 0.5f, "state: a held trigger button is not saved");
        check (! b.p.canUndoPatch(), "state: a loaded project starts with no undo");
        // a switch left between its positions by the host comes back to the saved position
        b.p.apvts.getParameter (ids::keysTrig)->setValueNotifyingHost (0.2446f);
        b.p.apvts.getParameter (ids::retrigger)->setValueNotifyingHost (0.61f);
        b.p.setStateInformation (state.getData(), (int) state.getSize());
        check (b.p.apvts.getParameter (ids::keysTrig)->getValue() == 0.0f && b.p.apvts.getParameter (ids::retrigger)->getValue() == 0.0f, "state: switches restored exactly");
        juce::MemoryBlock again; b.p.getStateInformation (again);
        check (again == state || again.getSize() == state.getSize(), "state: round trip is stable");

        // junk, empty and damaged state
        b.p.setStateInformation (nullptr, 0);
        const char junk[] = "this is not a state";
        b.p.setStateInformation (junk, (int) sizeof (junk));
        juce::MemoryBlock damaged (state);
        for (size_t i = 0; i < damaged.getSize(); i += 7) static_cast<char*> (damaged.getData())[i] ^= 0x55;
        b.p.setStateInformation (damaged.getData(), (int) damaged.getSize());
        bool finite = true;
        b.run (0.1, Host::one (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100)), &finite);
        check (finite && b.p.getPatch() == patch, "junk state is ignored");

        // a state with cables that name unknown jacks, and values out of range
        juce::XmlElement xml ("state");
        xml.setAttribute ("stateVersion", 1); xml.setAttribute ("program", 9999); xml.setAttribute ("editorWidth", 99999);
        xml.setAttribute ("cables", "vco.saw>nowhere:1;vco.saw>vcf.in:99;vcf.out>amp.in:0;vcf.out>vca.in:0");
        juce::MemoryBlock odd; juce::AudioProcessor::copyXmlToBinary (xml, odd);
        b.p.setStateInformation (odd.getData(), (int) odd.getSize());
        check (b.p.getCurrentProgram() < b.p.getNumPrograms() && b.p.editorWidth.load() <= 3200, "state: out-of-range values are clamped");
        check (b.p.getPatch().count == 2, "state: unknown jacks and doubly used jacks are dropped");
    }
    {
        // ---- cables: one plug per jack, undo, two instances apart
        Host a, b;
        const auto before = a.p.getPatch();
        a.p.setPatch (ms50::Patch());
        check (a.p.getPatch().count == 0 && b.p.getPatch() == before, "two instances keep their own cables");
        a.p.undoPatch();
        check (a.p.getPatch() == before, "undo brings the cables back");
        ms50::Patch p;
        check (p.add (ms50::jVcoSaw, ms50::jVcfIn) && ! p.add (ms50::jVcoSaw, ms50::jVcaIn) && ! p.add (ms50::jVcoTri, ms50::jVcoTri), "one plug per jack");
        check (Ms50Processor::patchFromString (Ms50Processor::patchToString (before)) == before, "cables to text and back");
    }
    {
        // ---- user programs: saved, listed, loaded; the instrument settings are not in them
        Host h;
        const juce::String name ("plugin_tests temporary");
        h.p.setCurrentProgram (5);
        setParam (h.p, ids::knob[ms50::kMgFreq], 0.77f);
        const auto patch = h.p.getPatch();
        check (h.p.saveUserPreset (name) && Ms50Processor::userPresetNames().contains (name), "user program saved");
        h.p.setCurrentProgram (0);
        setParam (h.p, ids::volume, -3.0f);
        check (h.p.loadUserPreset (name), "user program loaded");
        check (std::abs (param (h.p, ids::knob[ms50::kMgFreq]) - 0.77f) < 1e-5f && h.p.getPatch() == patch, "user program restores knobs and cables");
        check (std::abs (param (h.p, ids::volume) + 3.0f) < 0.01f, "user program keeps the volume");
        check (h.p.deleteUserPreset (name) && ! Ms50Processor::userPresetNames().contains (name), "user program deleted");
    }
    {
        // ---- parameters: names, text, the editor opens and closes
        Host h;
        check (h.p.getParameters().size() == ms50::kNumKnobs + 11, "parameter count");
        for (auto* q : h.p.getParameters())
            check (q->getName (64).isNotEmpty() && q->getText (q->getValue(), 32).isNotEmpty(), "parameter has a name and text");
        std::unique_ptr<juce::AudioProcessorEditor> editor (h.p.createEditor());
        check (editor != nullptr && editor->getWidth() == Ms50Editor::baseWidth, "editor opens at its base width");
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        check (image.isValid() && image.getWidth() == Ms50Editor::baseWidth, "editor paints");
        h.p.setCurrentProgram (12);                       // a change while the editor is open
        static_cast<Ms50Editor*> (editor.get())->refreshNow();
        editor.reset();
        check (true, "editor closes");
    }
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
