#pragma once
#include "LookAndFeel.h"
#include "../PluginProcessor.h"

// "GLOBAL CONTROL" — right-hand panel, collapsible by clicking its header
class GlobalPanel : public juce::Component, private juce::Timer
{
public:
    explicit GlobalPanel (TwinboxProcessor& p);
    ~GlobalPanel() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    bool isExpanded() const { return expanded; }
    void setExpanded (bool e);
    std::function<void()> onToggle;

    static constexpr int collapsedWidth = 34;
    static constexpr int expandedWidth  = 250;

private:
    void timerCallback() override { repaint (meterArea); }
    TwinboxProcessor& proc;
    bool expanded = true;
    Knob xfade { "A / B Mix", theme::accentG };
    Toggle multi { "MULTI OUT", theme::accentG };
    Knob master { "Master", theme::accentG };
    Knob tempo { "Tempo", theme::accentG };
    Toggle run { "RUN", theme::accentG };
    juce::Rectangle<int> meterArea, headerArea;
};
