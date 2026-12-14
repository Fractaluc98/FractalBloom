#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace bloom;

// ------------------------------------------------------------------ value text
static juce::String timeText (float seconds)
{
    if (seconds < 1.0f) return juce::String (seconds * 1000.0f, seconds < 0.1f ? 1 : 0) + " ms";
    return juce::String (seconds, 2) + " s";
}

juce::String bloomParamText (int p, float v)
{
    switch (p)
    {
        case pMorph:    return juce::String (map::morphRegion (v)) + " " + juce::String (juce::roundToInt (v * 100.0f)) + "%";
        case pAttack:   return timeText (map::attack (v));
        case pDecay:    return timeText (map::decay (v));
        case pRelease:  return timeText (map::release (v));
        case pDetune:   return juce::String (map::detuneCents (v), 1) + " ct";
        case pMaster:   return v <= 0.0f ? juce::String ("-inf dB") : juce::String (map::masterDb (v), 1) + " dB";
        case pTilt:     return v < 0.5f ? "Dark " + juce::String (juce::roundToInt ((0.5f - v) * 200.0f)) + "%"
                                        : "Bright " + juce::String (juce::roundToInt ((v - 0.5f) * 200.0f)) + "%";
        case pBond:     return v >= 0.5f ? "Harmonic " + juce::String (juce::roundToInt ((v - 0.5f) * 200.0f)) + "%"
                                         : "Bell " + juce::String (juce::roundToInt ((0.5f - v) * 200.0f)) + "%";
        case pPartials: return juce::String (map::partials (v));
        case pOctave:   { const int o = map::octave (v); return (o > 0 ? "+" : "") + juce::String (o); }
        case pUnison:   return juce::String (map::unison (v)) + (map::unison (v) == 1 ? " voice" : " voices");
        case pMode:     return map::index (v, 2) == 0 ? "MIDI" : "Audio";
        case pRoot:     { const int n = map::rootNote (v); return juce::String (noteName (n)) + juce::String (n / 12 - 1); }
        case pFreeze: case pLfo1Sync: case pLfo2Sync: return v > 0.5f ? "On" : "Off";
        case pLfo1Shape: case pLfo2Shape: return lfoShapeName (map::index (v, 5));
        case pLfo1Rate: case pLfo2Rate: return juce::String (map::lfoHz (v), 2) + " Hz";
        default:        return juce::String (juce::roundToInt (v * 100.0f)) + "%";
    }
}

// ------------------------------------------------------------------ layout
juce::AudioProcessorValueTreeState::ParameterLayout FractalBloomProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int p = 0; p < NumParams; ++p)
    {
        const auto& info = paramInfo (p);
        const juce::ParameterID id { info.id, 1 };
        if (info.kind == Kind::Continuous)
        {
            auto attrs = juce::AudioParameterFloatAttributes()
                             .withStringFromValueFunction ([p] (float v, int) { return bloomParamText (p, v); });
            layout.add (std::make_unique<juce::AudioParameterFloat> (id, info.name, juce::NormalisableRange<float> (0.0f, 1.0f), info.def01, attrs));
        }
        else if (info.kind == Kind::Bool)
        {
            layout.add (std::make_unique<juce::AudioParameterBool> (id, info.name, info.def01 > 0.5f));
        }
        else
        {
            juce::StringArray choices;
            for (int i = 0; i < info.steps; ++i)
                choices.add (bloomParamText (p, info.steps > 1 ? (float) i / (float) (info.steps - 1) : 0.0f));
            const int def = map::index (info.def01, info.steps);
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, info.name, choices, def));
        }
    }
    return layout;
}

FractalBloomProcessor::FractalBloomProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Audio In", juce::AudioChannelSet::stereo(), false)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FractalBloom", createLayout())
{
    for (int p = 0; p < NumParams; ++p)
        params[(size_t) p] = apvts.getParameter (paramInfo (p).id);
    syncBaseValues();
}

bool FractalBloomProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void FractalBloomProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    inputCopy.setSize (2, juce::jmax (1, samplesPerBlock));
    monoScratch.setSize (1, juce::jmax (1, samplesPerBlock));
    syncBaseValues();
    engine.prepare (sampleRate);
}

void FractalBloomProcessor::syncBaseValues()
{
    for (int p = 0; p < NumParams; ++p)
        engine.base[(size_t) p].store (params[(size_t) p]->getValue(), std::memory_order_relaxed);
}

void FractalBloomProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    syncBaseValues();

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            const double bpm = pos->getBpm().orFallback (120.0);
            const double ppq = pos->getPpqPosition().orFallback (0.0);
            engine.setTransport (bpm, pos->getIsPlaying(), ppq);
        }

    const int numIn = getMainBusNumInputChannels();
    const int numOut = getMainBusNumOutputChannels();
    const int n = buffer.getNumSamples();

    // copy the input before the buffer gets overwritten (in/out share channels)
    const bool haveInput = numIn > 0;
    if (haveInput)
    {
        inputCopy.setSize (2, n, false, false, true);
        inputCopy.copyFrom (0, 0, buffer, 0, 0, n);
        inputCopy.copyFrom (1, 0, buffer, numIn > 1 ? 1 : 0, 0, n);
    }

    float* outL = buffer.getWritePointer (0);
    float* outR = numOut > 1 ? buffer.getWritePointer (1) : nullptr;
    if (outR == nullptr)
    {
        monoScratch.setSize (1, n, false, false, true);
        outR = monoScratch.getWritePointer (0);
    }

    int pos = 0;
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > pos)
        {
            engine.render (outL + pos, outR + pos,
                           haveInput ? inputCopy.getReadPointer (0) + pos : nullptr,
                           haveInput ? inputCopy.getReadPointer (1) + pos : nullptr, at - pos);
            pos = at;
        }
        if (msg.isNoteOn()) engine.noteOn (msg.getNoteNumber(), msg.getFloatVelocity());
        else if (msg.isNoteOff()) engine.noteOff (msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) engine.allNotesOff();
        else if (msg.isPitchWheel()) engine.setPitchBend ((float) (msg.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
    }
    if (pos < n)
        engine.render (outL + pos, outR + pos,
                       haveInput ? inputCopy.getReadPointer (0) + pos : nullptr,
                       haveInput ? inputCopy.getReadPointer (1) + pos : nullptr, n - pos);

    if (numOut == 1)   // mono output: fold
        for (int i = 0; i < n; ++i) outL[i] = 0.5f * (outL[i] + outR[i]);

    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, n);
}

// ------------------------------------------------------------------ modulation
void FractalBloomProcessor::setModDepth (int lfo, int p, float depth)
{
    if (lfo < 0 || lfo > 1 || p < 0 || p >= NumParams || ! paramInfo (p).modulatable) return;
    engine.modDepth[(size_t) lfo][(size_t) p].store (juce::jlimit (-1.0f, 1.0f, depth));
    presetDirty = true;
}

// ------------------------------------------------------------------ presets
int FractalBloomProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String FractalBloomProcessor::getProgramName (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return {};
    return list[(size_t) index].name;
}

void FractalBloomProcessor::setCurrentProgram (int index) { loadPreset (index); }

void FractalBloomProcessor::loadPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    const auto& pr = list[(size_t) index];

    for (int p = 0; p < NumParams; ++p)
    {
        float v = paramInfo (p).def01;
        for (const auto& pv : pr.values)
            if (juce::String (pv.id) == paramInfo (p).id) v = pv.value;
        auto* prm = params[(size_t) p];
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (v);
        prm->endChangeGesture();
    }
    for (int l = 0; l < 2; ++l)
        for (int p = 0; p < NumParams; ++p)
            engine.modDepth[(size_t) l][(size_t) p].store (0.0f);
    for (const auto& m : pr.mods)
        for (int p = 0; p < NumParams; ++p)
            if (juce::String (m.id) == paramInfo (p).id)
                engine.modDepth[(size_t) juce::jlimit (0, 1, m.lfo)][(size_t) p].store (m.depth);

    currentPreset = index;
    syncBaseValues();
    engine.clearRequest = 1;     // every preset starts from a fresh field
    presetDirty = false;
}

// ------------------------------------------------------------------ state
void FractalBloomProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    juce::ValueTree mods ("MODS");
    for (int l = 0; l < 2; ++l)
        for (int p = 0; p < NumParams; ++p)
        {
            const float d = engine.modDepth[(size_t) l][(size_t) p].load();
            if (d != 0.0f)
                mods.setProperty (juce::String ("l") + juce::String (l + 1) + "_" + paramInfo (p).id, d, nullptr);
        }
    state.removeChild (state.getChildWithName ("MODS"), nullptr);
    state.appendChild (mods, nullptr);
    state.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void FractalBloomProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.hasType (apvts.state.getType())) return;

    auto mods = state.getChildWithName ("MODS");
    for (int l = 0; l < 2; ++l)
        for (int p = 0; p < NumParams; ++p)
        {
            const auto key = juce::String ("l") + juce::String (l + 1) + "_" + paramInfo (p).id;
            engine.modDepth[(size_t) l][(size_t) p].store (mods.isValid() ? (float) mods.getProperty (key, 0.0f) : 0.0f);
        }
    currentPreset = (int) state.getProperty ("preset", 0);
    state.removeChild (mods, nullptr);
    apvts.replaceState (state);
    syncBaseValues();
}

juce::AudioProcessorEditor* FractalBloomProcessor::createEditor() { return new FractalBloomEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FractalBloomProcessor(); }
