// Renders the plugin editor to a PNG without a host.
// usage: ui_snapshot <out.png> [scene] [scale] [program number]
// scenes: default, empty (no cables), keys, settings, about, story
#include "../plugin/PluginEditor.h"
#include "contenu/ui/Theme.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::String out = argc > 1 ? argv[1] : "ui.png";
    const juce::String scene = argc > 2 ? argv[2] : "default";
    const float scale = argc > 3 ? juce::String (argv[3]).getFloatValue() : 2.0f;
    const int program = argc > 4 ? juce::String (argv[4]).getIntValue() : 1;

    int result = 1;
    {
        Ms50Processor processor;
        processor.editorWidth.store (Ms50Editor::baseWidth);
        processor.showKeyboard.store (scene == "keys");
        processor.setCurrentProgram (program - 1);
        if (scene == "empty") processor.setPatch (ms50::Patch());
        processor.prepareToPlay (48000.0, 512);
        {
            // a held note, so the lamps and the meter show something
            juce::AudioBuffer<float> buffer (2, 512);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            for (int i = 0; i < 20; ++i) { processor.processBlock (buffer, midi); midi.clear(); }
        }

        contenu::colours::applyTheme (true);
        contenu::brand::LookAndFeel look;
        std::unique_ptr<juce::Component> editor;
        if (scene == "about") { editor = contenu::brand::createAboutPanel (ms50Product(), [] {}, [] {}); editor->setLookAndFeel (&look); }
        else if (scene == "story") editor = createMs50StoryPanel();
        else editor.reset (processor.createEditor());

        if (auto* e = dynamic_cast<Ms50Editor*> (editor.get()))
        {
            if (scene == "settings") e->showSettings (true);
            for (int i = 0; i < 40; ++i) e->refreshNow();   // lamps, meter, cables
        }
        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);
        juce::File file = juce::File::getCurrentWorkingDirectory().getChildFile (out);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat png;
        const bool ok = stream.openedOk() && png.writeImageToStream (image, stream);
        std::printf ("%s %s (%d x %d)\n", ok ? "wrote" : "FAILED", file.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
        editor->setLookAndFeel (nullptr);
        editor.reset();
        result = ok ? 0 : 1;
    }
    return result;
}
