#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Params.h"
#include "dsp/MicroEngine.h"
#include "dsp/LimeEngine.h"
#include "dsp/OutputNorm.h"
#include "dsp/MasterFilter.h"

class TwinboxProcessor : public juce::AudioProcessor, private juce::Timer, private juce::AudioProcessorListener
{
public:
    TwinboxProcessor();
    ~TwinboxProcessor() override;
    // output buses: 0 = "Main" (A/B mix; in MULTI OUT Section A, or silent when the "Section A" output is in use),
    // 1 = "Section B", 2 = "Section A" (multi-out; bus 1 stays Section B so that older sessions keep their routing)

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ------------------------------------------------------------------ public API for the editor
    // undo / redo of parameter edits (one transaction per gesture)
    juce::UndoManager undo;
    void undoEdit() { undo.undo(); }
    void redoEdit() { undo.redo(); }

    juce::AudioProcessorValueTreeState apvts;
    ModMatrix mod;                       // 3 LFOs per section: the engines read the modulated parameters
    SampleLibrary library;
    MicroEngine micro;
    LimeEngine  lime { library };

    juce::String channelName (int ch) const { return microNames[(size_t) ch]; }
    void setChannelName (int ch, const juce::String& n) { microNames[(size_t) ch] = n; }

    // Morph (Section A): store the current drum patches as the Left / Right morph targets
    void storeMorph (bool right);
    bool hasMorph (bool right) const { return right ? morphHasR : morphHasL; }

    // Copy / paste of a drum patch (Section A)
    void copyChannel (int ch);
    void pasteChannel (int ch);

    // Legacy import from an ensemble file (.ens) owned by the user (runs on a background thread)
    void importLegacy (const juce::File& ens, std::function<void (LegacyImporter::Result)> onDone,
                       std::function<void (float)> progress = {});

    float meter (int which) const { return meters[(size_t) which].load(); }   // 0 = A, 1 = B, 2 = Out
    bool normLimiting (int section) const { return (section == 0 ? normA : normB).limiting.load(); }
    bool isPlaying() const { return transportPlaying.load(); }
    bool hostIsPlaying() const { return hostPlaying.load(); }

    juce::ValueTree uiState { "UI" };   // editor persistent state (e.g. GLOBAL panel expanded)

private:
    void timerCallback() override;      // morph interpolation + section filter HP/BP/LP exclusivity (message thread)
    void enforceFilterExclusive();
    std::array<std::array<bool, 3>, 2> filterOnPrev {};
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const juce::AudioProcessorListener::ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override
    {
        if (juce::MessageManager::getInstanceWithoutCreating() != nullptr
            && juce::MessageManager::getInstance()->isThisTheMessageThread()) undo.beginNewTransaction();
    }
    void applyMorph (float m);

    std::array<juce::String, params::numMicroChannels> microNames;
    juce::ThreadPool importPool { 1 };

    // transport
    double sr = 44100.0;
    double internalPpq = 0.0;
    bool   wasPlaying = false;
    std::atomic<bool> transportPlaying { false }, hostPlaying { false };

    // section filters (HP / BP / LP, one at a time), one per section
    MasterFilter mfA, mfB;
    std::array<std::array<std::atomic<float>*, 7>, 2> pSf {};   // [section][hp_on, hp, bp_on, bp, lp_on, lp, res]
    SafetyLimiter safetyB, safetyA2;  // multi-out outputs ("Section B", "Section A") never clip either
    bool multiActive() const;
    OutputNorm normA, normB;          // NORM buttons of Section A / B
    SafetyLimiter safety;             // output never clips
    // each section is limited at -1 dBFS before the A/B mix: at any crossfade position (50 % included) the sum of the
    // two sections stays below -1 dBFS (with Master at 0 dB)
    SafetyLimiter secLimA { 0.891f }, secLimB { 0.891f };
    std::atomic<float>* pNormA = nullptr, *pNormB = nullptr, *pMidiTarget = nullptr;
    float  xfadeSm = 0.5f;
    juce::AudioBuffer<float> bufA, bufB;
    std::vector<TriggerEvent> midiA, midiB;
    std::array<std::atomic<float>, 3> meters {};

    // morph
    std::vector<float> morphL, morphR, clip;
    bool morphHasL = false, morphHasR = false, hasClip = false;
    float lastMorph = -1.0f;
    std::vector<juce::RangedAudioParameter*> morphParams;   // ordered [ch][suffix]

    std::atomic<float>* pXfade {}, *pMaster {}, *pTempo {}, *pRun {}, *pMorph {};
    std::atomic<float>* pMulti {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TwinboxProcessor)
};
