#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace params;

namespace
{
    // MIDI note map (one section at a time, chosen with the MIDI A / MIDI B buttons)
    //   Section A: 36..43 -> channels 1..8 (repeats every 8 keys)
    //   Section B: 36..41 -> Kick, Snare, Hat closed, Hat open, Tie, Pod (repeats every 6 keys)
    constexpr int midiNoteBase = 36;
}

TwinboxProcessor::TwinboxProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Main", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Section B", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("Section A", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, &undo, "DUALBOX", params::createLayout())
{
    mod.init (apvts);
    micro.bind (mod);
    micro.setClickLibrary (&library);
    lime.bind (mod);
    library.installFactoryIfMissing();
    library.reloadAll();

    static const char* names[] { "Kick", "Snare", "CH", "OH", "Clap", "Tom", "Rim", "Bell" };
    for (int i = 0; i < numMicroChannels; ++i) microNames[(size_t) i] = names[i];

    pXfade = apvts.getRawParameterValue (gXfade);
    {
        static const char* keys[] { "hp_on", "hp", "bp_on", "bp", "lp_on", "lp", "res" };
        for (int s = 0; s < 2; ++s)
            for (int k = 0; k < 7; ++k) pSf[(size_t) s][(size_t) k] = apvts.getRawParameterValue (sfId (s, keys[k]));
    }
    pMulti = apvts.getRawParameterValue (gMulti);
    pMaster = apvts.getRawParameterValue (gMaster);
    pTempo = apvts.getRawParameterValue (gTempo);
    pRun = apvts.getRawParameterValue (gRun);
    pMorph = apvts.getRawParameterValue (aMorph);
    pNormA = apvts.getRawParameterValue (aNorm);
    pNormB = apvts.getRawParameterValue (bNorm);
    pMidiTarget = apvts.getRawParameterValue (gMidiTarget);

    for (int ch = 0; ch < numMicroChannels; ++ch)
        for (auto* s : mt::patchSuffixes())
            morphParams.push_back (apvts.getParameter (a (ch, s)));

    uiState.setProperty ("globalExpanded", true, nullptr);
    addListener (this);
    startTimerHz (30);
}

TwinboxProcessor::~TwinboxProcessor() { stopTimer(); removeListener (this); }

bool TwinboxProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    // optional stereo outputs for MULTI OUT: "Section B" and "Section A"
    for (int i = 1; i < layouts.outputBuses.size(); ++i)
        if (! layouts.outputBuses[i].isDisabled() && layouts.outputBuses[i] != juce::AudioChannelSet::stereo()) return false;
    return layouts.outputBuses.size() <= 3;
}

static bool busOn (const juce::AudioProcessor& p, int index)
{
    auto* b = p.getBus (false, index);
    return b != nullptr && b->isEnabled() && b->getNumberOfChannels() == 2;
}

bool TwinboxProcessor::multiActive() const
{
    return pMulti->load() > 0.5f && (busOn (*this, 1) || busOn (*this, 2));
}

void TwinboxProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    micro.prepare (sampleRate);
    lime.prepare (sampleRate, samplesPerBlock);
    bufA.setSize (2, samplesPerBlock);
    bufB.setSize (2, samplesPerBlock);
    mfA.reset(); mfB.reset(); safetyB.prepare (sampleRate); safetyA2.prepare (sampleRate);
    normA.prepare (sampleRate); normB.prepare (sampleRate); safety.prepare (sampleRate);
    secLimA.prepare (sampleRate); secLimB.prepare (sampleRate);
    midiA.reserve (256); midiB.reserve (256);
    wasPlaying = false;
}

void TwinboxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (bufA.getNumSamples() < n) { bufA.setSize (2, n, false, false, true); bufB.setSize (2, n, false, false, true); }
    bufA.clear(); bufB.clear();

    // ------------------------------------------------------------ transport
    BlockTime bt;
    bt.numSamples = n;
    bt.bpm = pTempo->load();
    bool hostPlay = false;
    double hostPpq = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bt.bpm = *b;
            hostPlay = pos->getIsPlaying();
            if (auto p = pos->getPpqPosition()) hostPpq = *p;
        }
    hostPlaying.store (hostPlay);
    bt.ppqPerSample = bt.bpm / (60.0 * sr);

    if (hostPlay)
    {
        bt.playing = true;
        bt.ppqStart = hostPpq;
    }
    else if (pRun->load() > 0.5f)
    {
        if (! wasPlaying) internalPpq = 0.0;
        bt.playing = true;
        bt.ppqStart = internalPpq;
        internalPpq += bt.ppqPerSample * n;
    }
    bt.justStarted = bt.playing && ! wasPlaying;
    wasPlaying = bt.playing;
    transportPlaying.store (bt.playing);

    // ------------------------------------------------------------ LFOs -> modulated parameters for both engines
    mod.process (bt, sr, n);

    // ------------------------------------------------------------ MIDI
    midiA.clear(); midiB.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (! m.isNoteOn()) continue;
        const int note = m.getNoteNumber();
        const float vel = m.getFloatVelocity();
        // the MIDI keyboard / pads play ONE section at a time (MIDI A / MIDI B buttons): from C1 (note 36) upwards,
        // one sound per key; the row repeats every 8 (A) / 6 (B) keys so a 16-pad grid (Push, MPC...) covers it twice
        if (note < midiNoteBase) continue;
        const int idx = note - midiNoteBase;
        if (pMidiTarget->load() < 0.5f)
            midiA.push_back ({ meta.samplePosition, idx % numMicroChannels, vel });
        else
            midiB.push_back ({ meta.samplePosition, idx % LimeEngine::numTargets, vel });
    }

    // ------------------------------------------------------------ engines
    micro.process (bufA.getWritePointer (0), bufA.getWritePointer (1), n, bt, midiA);
    lime.process  (bufB.getWritePointer (0), bufB.getWritePointer (1), n, bt, midiB);
    normA.process (bufA.getWritePointer (0), bufA.getWritePointer (1), n, pNormA->load() > 0.5f);
    normB.process (bufB.getWritePointer (0), bufB.getWritePointer (1), n, pNormB->load() > 0.5f);
    // ------------------------------------------------------------ section filters (HP / BP / LP, one at a time)
    for (int s = 0; s < 2; ++s)
    {
        const auto& p = pSf[(size_t) s];
        MasterFilter::Settings fs;
        fs.hpOn = p[0]->load() > 0.5f; fs.hp = p[1]->load();
        fs.bpOn = ! fs.hpOn && p[2]->load() > 0.5f; fs.bp = p[3]->load();         // never more than one (automation)
        fs.lpOn = ! fs.hpOn && ! fs.bpOn && p[4]->load() > 0.5f; fs.lp = p[5]->load();
        fs.res = p[6]->load();
        auto& buf = s == 0 ? bufA : bufB;
        (s == 0 ? mfA : mfB).process (buf.getWritePointer (0), buf.getWritePointer (1), n, sr, fs);
    }
    secLimA.process (bufA.getWritePointer (0), bufA.getWritePointer (1), n);
    secLimB.process (bufB.getWritePointer (0), bufB.getWritePointer (1), n);

    // ------------------------------------------------------------ A/B mix -> master volume
    // normal: one stereo output = linear A/B crossfade.  MULTI OUT: Section B on the "Section B" output, Section A on
    // the "Section A" output (or on the main output when "Section A" is not enabled in the host); crossfader not used
    const float xTarget = pXfade->load() * 0.01f;
    const float master = juce::Decibels::decibelsToGain (pMaster->load(), -60.0f);
    const bool multi = multiActive();

    auto mainOut = getBusBuffer (buffer, false, 0);
    auto* aL = bufA.getReadPointer (0); auto* aR = bufA.getReadPointer (1);
    auto* bL = bufB.getReadPointer (0); auto* bR = bufB.getReadPointer (1);
    auto* oL = mainOut.getWritePointer (0); auto* oR = mainOut.getWritePointer (1);
    float pkA = 0, pkB = 0, pkO = 0;
    for (int i = 0; i < n; ++i)
    {
        pkA = juce::jmax (pkA, std::abs (aL[i]), std::abs (aR[i]));
        pkB = juce::jmax (pkB, std::abs (bL[i]), std::abs (bR[i]));
    }

    if (multi)
    {
        const bool outA = busOn (*this, 2), outB = busOn (*this, 1);
        auto route = [&] (const float* sL, const float* sR, float* dL, float* dR, SafetyLimiter& lim)
        {
            for (int i = 0; i < n; ++i) { dL[i] = sL[i] * master; dR[i] = sR[i] * master; }
            lim.process (dL, dR, n);                         // every output never clips (ceiling -0.3 dBFS)
            for (int i = 0; i < n; ++i) pkO = juce::jmax (pkO, std::abs (dL[i]), std::abs (dR[i]));
        };
        if (outB) { auto o = getBusBuffer (buffer, false, 1); route (bL, bR, o.getWritePointer (0), o.getWritePointer (1), safetyB); }
        if (outA) { auto o = getBusBuffer (buffer, false, 2); route (aL, aR, o.getWritePointer (0), o.getWritePointer (1), safetyA2); }
        else route (aL, aR, oL, oR, safety);                 // main output = Section A (main stays silent when "Section A" is used)
        xfadeSm = xTarget;
    }
    else
    {
        for (int i = 0; i < n; ++i)
        {
            xfadeSm += 0.002f * (xTarget - xfadeSm);
            // linear crossfade: 0 % = only A, 50 % = 50 % A + 50 % B, 100 % = only B
            oL[i] = aL[i] * (1.0f - xfadeSm) + bL[i] * xfadeSm;
            oR[i] = aR[i] * (1.0f - xfadeSm) + bR[i] * xfadeSm;
        }
        for (int i = 0; i < n; ++i) { oL[i] *= master; oR[i] *= master; }
        safety.process (oL, oR, n);                          // the output never clips (ceiling -0.3 dBFS)
        for (int i = 0; i < n; ++i) pkO = juce::jmax (pkO, std::abs (oL[i]), std::abs (oR[i]));
        // extra outputs enabled but MULTI OUT off: silent (the buffer was cleared at the top of the block)
    }
    auto decayMeter = [] (std::atomic<float>& m, float pk) { m.store (juce::jmax (pk, m.load() * 0.92f)); };
    decayMeter (meters[0], pkA);
    decayMeter (meters[1], pkB);
    decayMeter (meters[2], pkO);
    midi.clear();
}

//==============================================================================
//  Morph / copy-paste (message thread)
//==============================================================================
void TwinboxProcessor::storeMorph (bool right)
{
    auto& dst = right ? morphR : morphL;
    dst.clear();
    for (auto* p : morphParams) dst.push_back (p->getValue());
    (right ? morphHasR : morphHasL) = true;
    lastMorph = -1.0f;
}

void TwinboxProcessor::applyMorph (float m)
{
    if (! (morphHasL && morphHasR)) return;
    for (size_t i = 0; i < morphParams.size(); ++i)
    {
        auto* p = morphParams[i];
        float v = morphL[i] + (morphR[i] - morphL[i]) * m;
        if (dynamic_cast<juce::AudioParameterChoice*> (p) != nullptr || dynamic_cast<juce::AudioParameterBool*> (p) != nullptr)
            v = m < 0.5f ? morphL[i] : morphR[i];
        if (std::abs (p->getValue() - v) > 1.0e-6f)
            p->setValueNotifyingHost (v);
    }
}

void TwinboxProcessor::enforceFilterExclusive()
{
    static const char* onKeys[] { "hp_on", "bp_on", "lp_on" };
    for (int s = 0; s < 2; ++s)
    {
        std::array<bool, 3> now {};
        for (int k = 0; k < 3; ++k) now[(size_t) k] = pSf[(size_t) s][(size_t) (k * 2)]->load() > 0.5f;
        int newest = -1;
        for (int k = 0; k < 3; ++k) if (now[(size_t) k] && ! filterOnPrev[(size_t) s][(size_t) k]) newest = k;
        if (newest < 0 && (int) now[0] + (int) now[1] + (int) now[2] > 1)     // several on with no new one (old session)
            for (int k = 0; k < 3 && newest < 0; ++k) if (now[(size_t) k]) newest = k;
        if (newest >= 0)
            for (int k = 0; k < 3; ++k)
                if (k != newest && now[(size_t) k])
                    if (auto* p = apvts.getParameter (sfId (s, onKeys[k])))
                    {
                        p->beginChangeGesture(); p->setValueNotifyingHost (0.0f); p->endChangeGesture();
                        now[(size_t) k] = false;
                    }
        filterOnPrev[(size_t) s] = now;
    }
}

void TwinboxProcessor::timerCallback()
{
    enforceFilterExclusive();
    const float m = pMorph->load();
    if (std::abs (m - lastMorph) > 1.0e-4f)
    {
        if (lastMorph >= 0.0f) applyMorph (m);
        lastMorph = m;
    }
}

void TwinboxProcessor::copyChannel (int ch)
{
    const auto& sfx = mt::patchSuffixes();
    clip.clear();
    for (auto* s : sfx) clip.push_back (apvts.getParameter (a (ch, s))->getValue());
    hasClip = true;
}

void TwinboxProcessor::pasteChannel (int ch)
{
    if (! hasClip) return;
    const auto& sfx = mt::patchSuffixes();
    for (size_t i = 0; i < sfx.size(); ++i)
    {
        auto* p = apvts.getParameter (a (ch, sfx[i]));
        p->beginChangeGesture();
        p->setValueNotifyingHost (clip[i]);
        p->endChangeGesture();
    }
}

void TwinboxProcessor::importLegacy (const juce::File& ens, std::function<void (LegacyImporter::Result)> onDone,
                                     std::function<void (float)> progress)
{
    importPool.addJob ([this, ens, onDone, progress]
    {
        auto r = LegacyImporter::run (ens, progress);
        juce::MessageManager::callAsync ([this, r, onDone]
        {
            for (int m = 0; m < SampleLibrary::numModules; ++m)
                if (library.source (m) == SampleLibrary::legacy) library.setSource (m, SampleLibrary::legacy);
            if (onDone) onDone (r);
        });
    });
}

//==============================================================================
//  State
//==============================================================================
void TwinboxProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree root ("DUALBOX_STATE");
    root.appendChild (apvts.copyState(), nullptr);
    root.appendChild (micro.saveState(), nullptr);
    root.appendChild (lime.saveState(), nullptr);
    root.appendChild (library.saveState(), nullptr);

    juce::ValueTree names ("NAMES");
    for (int i = 0; i < numMicroChannels; ++i) names.setProperty ("n" + juce::String (i), microNames[(size_t) i], nullptr);
    root.appendChild (names, nullptr);

    juce::ValueTree morph ("MORPH");
    auto toStr = [] (const std::vector<float>& v) { juce::StringArray s; for (auto x : v) s.add (juce::String (x, 5)); return s.joinIntoString (","); };
    if (morphHasL) morph.setProperty ("L", toStr (morphL), nullptr);
    if (morphHasR) morph.setProperty ("R", toStr (morphR), nullptr);
    root.appendChild (morph, nullptr);
    root.appendChild (uiState.createCopy(), nullptr);

    if (auto xml = root.createXml()) copyXmlToBinary (*xml, destData);
}

void TwinboxProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;
    auto root = juce::ValueTree::fromXml (*xml);
    if (! root.hasType ("DUALBOX_STATE")) return;

    if (auto s = root.getChildWithName (apvts.state.getType()); s.isValid())
    {
        // sessions saved before v2.18 have one master filter: copy its settings into both section filters
        auto s2 = s.createCopy();
        if (! s2.getChildWithProperty ("id", sfId (0, "hp_on")).isValid())
            for (auto& ids : legacyMasterFilterIds)
                if (auto old = s2.getChildWithProperty ("id", ids[0]); old.isValid())
                    for (int sec = 0; sec < 2; ++sec)
                    {
                        juce::ValueTree p ("PARAM");
                        p.setProperty ("id", sfId (sec, ids[1]), nullptr);
                        p.setProperty ("value", old.getProperty ("value"), nullptr);
                        s2.appendChild (p, nullptr);
                    }
        apvts.replaceState (s2);
    }
    micro.loadState (root.getChildWithName ("MICRO_PATTERNS"));
    lime.loadState (root.getChildWithName ("LIME_PATTERNS"));
    library.loadState (root.getChildWithName ("SAMPLE_FOLDERS"));

    if (auto names = root.getChildWithName ("NAMES"); names.isValid())
        for (int i = 0; i < numMicroChannels; ++i)
            microNames[(size_t) i] = names.getProperty ("n" + juce::String (i), microNames[(size_t) i]).toString();

    auto fromStr = [this] (const juce::String& s, std::vector<float>& v)
    {
        juce::StringArray t; t.addTokens (s, ",", {});
        if (t.size() != (int) morphParams.size()) return false;
        v.clear(); for (auto& x : t) v.push_back (x.getFloatValue());
        return true;
    };
    if (auto m = root.getChildWithName ("MORPH"); m.isValid())
    {
        morphHasL = fromStr (m.getProperty ("L").toString(), morphL);
        morphHasR = fromStr (m.getProperty ("R").toString(), morphR);
    }
    lastMorph = pMorph->load();
    if (auto ui = root.getChildWithName ("UI"); ui.isValid()) uiState.copyPropertiesFrom (ui, nullptr);
}

juce::AudioProcessorEditor* TwinboxProcessor::createEditor() { return new TwinboxEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TwinboxProcessor(); }
