#pragma once
#include "LookAndFeel.h"
#include "../PluginProcessor.h"

// Small display of a section filter response
class FilterCurve : public juce::Component, private juce::Timer
{
public:
    FilterCurve (TwinboxProcessor& p, int s, juce::Colour c) : proc (p), section (s), accent (c) { startTimerHz (20); }
    ~FilterCurve() override { stopTimer(); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    float v (const char* key) const { return proc.apvts.getRawParameterValue (params::sfId (section, key))->load(); }
    TwinboxProcessor& proc;
    int section;
    juce::Colour accent;
    std::array<float, 7> last {};
};

// "FILTER" panel of Section A / Section B (ex master filter of GLOBAL CONTROL): HP / BP / LP, only one switched on at a
// time (switching one on switches the others off), shared Resonance, response curve.
class SectionFilterPanel : public Panel
{
public:
    SectionFilterPanel (TwinboxProcessor& p, int section, juce::Colour accent);
    void resized() override;
private:
    Knob hp, bp, lp, res;
    Toggle hpOn, bpOn, lpOn;
    FilterCurve curve;
};
