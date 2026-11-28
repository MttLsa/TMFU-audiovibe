#pragma once
#include "PluginProcessor.h"
#include "gui/LookAndFeel.h"
#include "gui/MicroSection.h"
#include "gui/LimeSection.h"
#include "gui/GlobalPanel.h"
#include "gui/PresetBrowser.h"

// Main view laid out at a fixed design size and scaled to the editor size.
class MainView : public juce::Component
{
public:
    explicit MainView (TwinboxProcessor& p);
    void paint (juce::Graphics&) override;
    void resized() override;
    int designWidth() const;          // preferred width (wide, ~16:10)
    int minimumWidth() const;         // narrowest layout
    int sectionWidth() const;         // current width of the two sections (grows with the window)
    static constexpr int minSectionWidth = 1400, preferredSectionWidth = 1780, heightA = 500, heightB = 740, margin = 8;
    static constexpr int titleH = 46;
    static constexpr int designHeight = titleH + heightA + margin + heightB + margin;
    GlobalPanel global;
private:
    void openBrowser (int section);
    TwinboxProcessor& proc;
    MicroSection sectionA;
    LimeSection  sectionB;
    juce::TextButton undoBtn { "UNDO" }, redoBtn { "REDO" };
    std::array<std::unique_ptr<ExpandWindow>, 2> browsers;
};

class TwinboxEditor : public juce::AudioProcessorEditor
{
public:
    explicit TwinboxEditor (TwinboxProcessor&);
    ~TwinboxEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void updateSizeForGlobal();
    int designW = 0;
    TwinboxProcessor& proc;
    TwinLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };
    MainView view;
    float scale = 0.8f;
    bool adjusting = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TwinboxEditor)
};
