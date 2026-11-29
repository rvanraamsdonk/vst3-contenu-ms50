#pragma once

#include "PluginProcessor.h"
#include "Layout.h"
#include "contenu/ui/Brand.h"
#include "contenu/ui/Standalone.h"

contenu::brand::Product ms50Product();

// The editor: the unit's front under the Contenu bar, with the cables on top. Below the junctions sits
// the keyboard interface, which stands in for the keyboard of the manual's setting charts.
class Ms50Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Ms50Editor (Ms50Processor&);
    ~Ms50Editor() override;
    void resized() override;
    void showSettings (bool on);          // for the snapshot tool
    void refreshNow() { timerCallback(); } // what the timer does 30 times a second

    static constexpr int baseWidth = layout::kBaseWidth;
    static constexpr int sizeSteps[] = { 60, 75, 85, 100, 110, 125, 150, 175, 200 };

private:
    class Panel;
    void timerCallback() override;
    int baseHeight() const;
    void applyLayout();
    void promptSavePreset();
    void showMenu (juce::Component& target);
    bool sizeFits (int percent) const;

    Ms50Processor& processor;
    struct DarkTheme { DarkTheme(); } darkTheme;   // the Contenu kit in its dark palette, before its look is built
    contenu::brand::LookAndFeel brandLook;         // menus and dialogs, as in every Contenu product
    std::unique_ptr<Panel> panel;
    contenu::standalone::Window appWindow;         // the standalone app's title bar; nothing in a host

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Ms50Editor)
};

std::unique_ptr<juce::Component> createMs50StoryPanel();   // "How this was made", for the About box and the snapshot tool
