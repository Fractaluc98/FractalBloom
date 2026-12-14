#pragma once

#include "PluginProcessor.h"
#include "Components.h"

class FractalBloomEditor : public juce::AudioProcessorEditor,
                           public juce::DragAndDropContainer,
                           private juce::Timer
{
public:
    explicit FractalBloomEditor (FractalBloomProcessor&);
    ~FractalBloomEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    void stepPreset (int delta);
    void showPresetMenu();
    void drawSection (juce::Graphics&, juce::Rectangle<int> area, const juce::String& title, juce::Colour accent) const;

    FractalBloomProcessor& proc;
    juce::TooltipWindow tooltips { this, 600 };

    ui::FieldView field;
    ui::XYPad pad;
    std::vector<std::unique_ptr<ui::Knob>> knobs;
    std::vector<std::unique_ptr<ui::ChoiceBox>> boxes;
    ui::LedToggle freeze;
    ui::LfoPanel lfo1, lfo2;
    ui::Knob mainKnob;

    juce::TextButton reseedButton { "RESEED" }, clearButton { "CLEAR" };

    // layout rectangles
    juce::Rectangle<int> headerArea, presetArea, presetPrev, presetNext, meterArea;
    juce::Rectangle<int> secField, secMemory, secTone, secVoice, secFx, padSection;

    float meterLevel = 0.0f;
    int lastPresetShown = -1;
    bool lastDirtyShown = false;

    ui::Knob* addKnob (int param, const juce::String& label);
    ui::ChoiceBox* addBox (int param, const juce::String& label);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractalBloomEditor)
};
