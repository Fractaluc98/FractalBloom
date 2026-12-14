#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/BloomEngine.h"
#include "Presets.h"

// Human readable value text for a parameter (normalised value in)
juce::String bloomParamText (int paramIndex, float value01);

class FractalBloomProcessor : public juce::AudioProcessor
{
public:
    FractalBloomProcessor();
    ~FractalBloomProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "FractalBloom"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- used by the editor
    juce::AudioProcessorValueTreeState apvts;
    bloom::BloomEngine engine;

    juce::RangedAudioParameter* param (int p) const { return params[(size_t) p]; }
    float getModDepth (int lfo, int p) const { return engine.modDepth[(size_t) lfo][(size_t) p].load(); }
    void setModDepth (int lfo, int p, float depth);
    void loadPreset (int index);
    bool isPresetDirty() const { return presetDirty.load(); }
    juce::String getCurrentPresetName() const;
    juce::String getCurrentPresetCategory() const;

    static juce::File userPresetFolder();
    juce::Array<juce::File> getUserPresets() const;
    bool saveUserPreset (const juce::File& file);
    bool loadUserPreset (const juce::File& file);
    void randomise();
    void markDirty() { presetDirty = true; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void syncBaseValues();

    std::array<juce::RangedAudioParameter*, bloom::NumParams> params {};
    juce::AudioBuffer<float> inputCopy, monoScratch;
    int currentPreset = 0;
    juce::String currentName { "Init" };
    juce::Random rng;
    std::atomic<bool> presetDirty { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractalBloomProcessor)
};
