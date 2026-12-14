#include "PluginEditor.h"

using namespace bloom;

namespace
{
    constexpr int kWidth = 1060, kHeight = 664;
    constexpr int kCell = 56, kBoxW = 76;

    class BloomLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        BloomLookAndFeel()
        {
            setColour (juce::TextButton::buttonColourId, ui::col::panel.brighter (0.05f));
            setColour (juce::TextButton::textColourOffId, ui::col::text);
            setColour (juce::TooltipWindow::backgroundColourId, ui::col::panel.brighter (0.1f));
            setColour (juce::TooltipWindow::textColourId, ui::col::text);
            setColour (juce::TooltipWindow::outlineColourId, ui::col::panelEdge);
            setColour (juce::PopupMenu::backgroundColourId, ui::col::panel);
            setColour (juce::PopupMenu::textColourId, ui::col::text);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, ui::col::bloom.withAlpha (0.35f));
            setColour (juce::PopupMenu::headerTextColourId, ui::col::amber);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (down ? ui::col::bloom.withAlpha (0.35f) : (over ? ui::col::panel.brighter (0.15f) : ui::col::panel.brighter (0.05f)));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (over ? ui::col::bloom.withAlpha (0.8f) : ui::col::panelEdge.brighter (0.3f));
            g.drawRoundedRectangle (r, 5.0f, 1.0f);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int) override { return ui::font (11.0f, true); }
    };

    BloomLookAndFeel& lnf()
    {
        static BloomLookAndFeel l;
        return l;
    }
}

FractalBloomEditor::FractalBloomEditor (FractalBloomProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      field (p), pad (p),
      freeze (p, pFreeze, "FREEZE", ui::col::memory),
      lfo1 (p, 0), lfo2 (p, 1),
      mainKnob (p, pMaster, "Main", true)
{
    setLookAndFeel (&lnf());

    addAndMakeVisible (field);
    addAndMakeVisible (pad);
    addAndMakeVisible (freeze);
    addAndMakeVisible (lfo1);
    addAndMakeVisible (lfo2);
    addAndMakeVisible (mainKnob);

    // FIELD
    for (auto [prm, name] : { std::pair<int, const char*> { pSpeed, "Speed" }, { pDiffusion, "Diffusion" }, { pDrift, "Drift" },
                              { pGravity, "Gravity" }, { pSeed, "Seed" } })
        addKnob (prm, name);
    // MEMORY
    addKnob (pWrite, "Write");
    addKnob (pMemory, "Memory");
    addBox (pMode, "Mode");
    addBox (pRoot, "Root");
    // TONE
    addKnob (pTilt, "Tilt");
    addKnob (pBond, "Bond");
    addKnob (pBuzz, "Buzz");
    addBox (pPartials, "Partials");
    addBox (pOctave, "Octave");
    // VOICE
    for (auto [prm, name] : { std::pair<int, const char*> { pAttack, "Attack" }, { pDecay, "Decay" }, { pSustain, "Sustain" },
                              { pRelease, "Release" } })
        addKnob (prm, name);
    addBox (pUnison, "Unison");
    addKnob (pDetune, "Detune");
    addKnob (pWidth, "Width");
    addKnob (pNoise, "Noise");
    // FX
    addKnob (pDrive, "Drive");
    addKnob (pReverb, "Reverb");
    addKnob (pSize, "Size");
    // pad axes as knobs (drop targets + exact values)
    addKnob (pMorph, "Morph");
    addKnob (pGrowth, "Growth");

    reseedButton.setTooltip ("Plant new seeds into the field");
    clearButton.setTooltip ("Clear field and memory");
    reseedButton.onClick = [this] { proc.engine.seedRequest = 1; };
    clearButton.onClick = [this] { proc.engine.clearRequest = 1; };
    addAndMakeVisible (reseedButton);
    addAndMakeVisible (clearButton);

    setSize (kWidth, kHeight);
    startTimerHz (30);
}

FractalBloomEditor::~FractalBloomEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

ui::Knob* FractalBloomEditor::addKnob (int param, const juce::String& label)
{
    knobs.push_back (std::make_unique<ui::Knob> (proc, param, label));
    addAndMakeVisible (*knobs.back());
    return knobs.back().get();
}

ui::ChoiceBox* FractalBloomEditor::addBox (int param, const juce::String& label)
{
    boxes.push_back (std::make_unique<ui::ChoiceBox> (proc, param, label));
    addAndMakeVisible (*boxes.back());
    return boxes.back().get();
}

// ------------------------------------------------------------------ layout
void FractalBloomEditor::resized()
{
    auto findKnob = [this] (int prm) -> juce::Component* { for (auto& k : knobs) if (k->getParamIndex() == prm) return k.get(); return nullptr; };
    auto findBox = [this] (int idx) -> juce::Component* { return boxes[(size_t) idx].get(); };

    auto b = getLocalBounds().reduced (16, 0);

    // header
    headerArea = b.removeFromTop (58);
    {
        auto h = headerArea.reduced (0, 10);
        auto right = h.removeFromRight (250);
        meterArea = right.removeFromRight (10).reduced (0, 2);
        right.removeFromRight (6);
        mainKnob.setBounds (right.removeFromRight (58).withSizeKeepingCentre (58, 52));
        right.removeFromRight (10);
        clearButton.setBounds (right.removeFromRight (62).withSizeKeepingCentre (62, 26));
        right.removeFromRight (6);
        reseedButton.setBounds (right.removeFromRight (70).withSizeKeepingCentre (70, 26));

        presetArea = juce::Rectangle<int> (0, 0, 300, 30).withCentre ({ getWidth() / 2 - 40, headerArea.getCentreY() });
        presetPrev = presetArea.removeFromLeft (28);
        presetNext = presetArea.removeFromRight (28);
    }

    b.removeFromTop (6);

    // row A: field view + pad
    auto rowA = b.removeFromTop (290);
    padSection = rowA.removeFromRight (354);
    rowA.removeFromRight (12);
    field.setBounds (rowA);
    {
        auto ps = padSection.reduced (10);
        ps.removeFromTop (18);
        auto knobsRow = ps.removeFromBottom (62);
        ps.removeFromBottom (6);
        pad.setBounds (ps);
        auto k = knobsRow.withSizeKeepingCentre (2 * kCell + 40, 62);
        findKnob (pMorph)->setBounds (k.removeFromLeft (kCell));
        findKnob (pGrowth)->setBounds (k.removeFromRight (kCell));
    }

    b.removeFromTop (10);

    // helper: lay out items left-to-right inside a section
    auto place = [] (juce::Rectangle<int> sec, std::initializer_list<std::pair<juce::Component*, int>> items)
    {
        auto r = sec.reduced (8, 0);
        r.removeFromTop (24);
        r.removeFromBottom (6);
        int total = 0;
        for (auto& it : items) total += it.second;
        const int spare = juce::jmax (0, r.getWidth() - total);
        const int gap = items.size() > 1 ? spare / (int) items.size() : 0;
        r.removeFromLeft (gap / 2);
        for (auto& it : items)
        {
            auto cell = r.removeFromLeft (it.second);
            if (it.first != nullptr) it.first->setBounds (cell.withSizeKeepingCentre (it.second, juce::jmin (cell.getHeight(), 70)));
            r.removeFromLeft (gap);
        }
    };

    // row B
    auto rowB = b.removeFromTop (128);
    const int wField = 5 * kCell + 56, wMem = 2 * kCell + 2 * kBoxW + 40;
    secField = rowB.removeFromLeft (wField);
    rowB.removeFromLeft (10);
    secMemory = rowB.removeFromLeft (wMem);
    rowB.removeFromLeft (10);
    secTone = rowB;
    place (secField, { { findKnob (pSpeed), kCell }, { findKnob (pDiffusion), kCell }, { findKnob (pDrift), kCell }, { findKnob (pGravity), kCell }, { findKnob (pSeed), kCell } });
    freeze.setBounds (secField.getRight() - 84, secField.getY() + 5, 76, 18);
    place (secMemory, { { findKnob (pWrite), kCell }, { findKnob (pMemory), kCell }, { findBox (0), kBoxW }, { findBox (1), kBoxW } });
    place (secTone, { { findKnob (pTilt), kCell }, { findKnob (pBond), kCell }, { findKnob (pBuzz), kCell }, { findBox (2), kBoxW }, { findBox (3), kBoxW } });

    b.removeFromTop (10);

    // row C
    auto rowC = b.removeFromTop (150);
    const int wVoice = 7 * kCell + kBoxW + 40, wFx = 3 * kCell + 30;
    secVoice = rowC.removeFromLeft (wVoice);
    rowC.removeFromLeft (10);
    secFx = rowC.removeFromLeft (wFx);
    rowC.removeFromLeft (10);
    const int lfoW = (rowC.getWidth() - 10) / 2;
    lfo1.setBounds (rowC.removeFromLeft (lfoW));
    rowC.removeFromLeft (10);
    lfo2.setBounds (rowC);
    place (secVoice, { { findKnob (pAttack), kCell }, { findKnob (pDecay), kCell }, { findKnob (pSustain), kCell }, { findKnob (pRelease), kCell },
                       { findBox (4), kBoxW }, { findKnob (pDetune), kCell }, { findKnob (pWidth), kCell }, { findKnob (pNoise), kCell } });
    place (secFx, { { findKnob (pDrive), kCell }, { findKnob (pReverb), kCell }, { findKnob (pSize), kCell } });
}

// ------------------------------------------------------------------ painting
void FractalBloomEditor::drawSection (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title, juce::Colour accent) const
{
    auto r = area.toFloat();
    g.setColour (ui::col::panel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (ui::col::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (r.getX() + 10.0f, r.getY() + 10.0f, 3.0f, 10.0f, 1.5f);
    g.setColour (ui::col::text.withAlpha (0.9f));
    g.setFont (ui::font (11.0f, true));
    g.drawText (title, (int) r.getX() + 18, (int) r.getY() + 6, 200, 18, juce::Justification::centredLeft);
}

void FractalBloomEditor::paint (juce::Graphics& g)
{
    g.fillAll (ui::col::bg);

    // subtle glow behind the header
    g.setGradientFill (juce::ColourGradient (ui::col::bloom.withAlpha (0.10f), 0.0f, 0.0f, ui::col::bg.withAlpha (0.0f), 0.0f, 90.0f, false));
    g.fillRect (getLocalBounds().removeFromTop (90));

    // logo
    auto h = headerArea;
    g.setFont (ui::font (24.0f, true));
    g.setGradientFill (juce::ColourGradient (ui::col::bloom, (float) h.getX(), 0.0f, ui::col::amber, (float) h.getX() + 190.0f, 0.0f, false));
    g.drawText ("FractalBloom", h.withWidth (200), juce::Justification::centredLeft);
    g.setFont (ui::font (10.0f));
    g.setColour (ui::col::dim);
    g.drawText ("by Fractaluc  v" JucePlugin_VersionString, h.withX (h.getX() + 182).withWidth (140), juce::Justification::centredLeft);

    // preset bar
    {
        auto full = presetPrev.getUnion (presetNext).getUnion (presetArea).toFloat();
        g.setColour (ui::col::panel);
        g.fillRoundedRectangle (full, 6.0f);
        g.setColour (ui::col::panelEdge.brighter (0.25f));
        g.drawRoundedRectangle (full.reduced (0.5f), 6.0f, 1.0f);
        g.setColour (ui::col::dim);
        g.setFont (ui::font (12.0f, true));
        g.drawText ("<", presetPrev, juce::Justification::centred);
        g.drawText (">", presetNext, juce::Justification::centred);
        const int idx = proc.getCurrentProgram();
        const auto& list = factoryPresets();
        juce::String name = idx >= 0 && idx < (int) list.size() ? juce::String (list[(size_t) idx].name) : juce::String ("Custom");
        juce::String cat = idx >= 0 && idx < (int) list.size() ? juce::String (list[(size_t) idx].category).toUpperCase() : juce::String();
        if (proc.isPresetDirty()) name << " *";
        auto pa = presetArea;
        g.setColour (ui::col::amber.withAlpha (0.8f));
        g.setFont (ui::font (9.5f, true));
        g.drawText (cat, pa.removeFromLeft (70), juce::Justification::centredLeft);
        g.setColour (ui::col::text);
        g.setFont (ui::font (13.0f, true));
        g.drawText (name, pa, juce::Justification::centredLeft);
    }

    // output meter
    {
        auto m = meterArea.toFloat();
        g.setColour (ui::col::bg.brighter (0.05f));
        g.fillRoundedRectangle (m, 3.0f);
        const float db = juce::Decibels::gainToDecibels (meterLevel, -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        auto fill = m.withTop (m.getBottom() - m.getHeight() * frac);
        g.setColour (db > -1.0f ? juce::Colour (0xffff5050) : (db > -6.0f ? ui::col::amber : ui::col::memory));
        g.fillRoundedRectangle (fill, 3.0f);
    }

    // sections
    drawSection (g, padSection, "MORPH  /  GROWTH", ui::col::amber);
    drawSection (g, secField, "FIELD", ui::col::bloom);
    drawSection (g, secMemory, "MEMORY", ui::col::memory);
    drawSection (g, secTone, "TONE", ui::col::amber);
    drawSection (g, secVoice, "VOICE", ui::col::bloom);
    drawSection (g, secFx, "FX", ui::col::amber);
}

// ------------------------------------------------------------------ interaction
void FractalBloomEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.getPosition();
    if (presetPrev.contains (pos)) stepPreset (-1);
    else if (presetNext.contains (pos)) stepPreset (1);
    else if (presetArea.contains (pos)) showPresetMenu();
}

void FractalBloomEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (presetArea.getUnion (presetPrev).getUnion (presetNext).contains (e.getPosition()))
    {
        if (w.deltaY > 0) stepPreset (-1);
        else if (w.deltaY < 0) stepPreset (1);
    }
}

void FractalBloomEditor::stepPreset (int delta)
{
    const int n = proc.getNumPrograms();
    proc.loadPreset ((proc.getCurrentProgram() + delta + n) % n);
    repaint();
}

void FractalBloomEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto& list = factoryPresets();
    juce::StringArray cats;
    for (const auto& pr : list) cats.addIfNotAlreadyThere (pr.category);
    for (const auto& c : cats)
    {
        menu.addSectionHeader (c.toUpperCase());
        for (int i = 0; i < (int) list.size(); ++i)
            if (c == list[(size_t) i].category)
                menu.addItem (i + 1, list[(size_t) i].name, true, i == proc.getCurrentProgram());
    }
    juce::Component::SafePointer<FractalBloomEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (presetArea)), [safe] (int r)
    {
        if (safe != nullptr && r > 0) { safe->proc.loadPreset (r - 1); safe->repaint(); }
    });
}

void FractalBloomEditor::timerCallback()
{
    field.tick();
    lfo1.tick();
    lfo2.tick();

    // field activity drives the glow of the pad puck
    float act = 0.0f;
    for (int i = 0; i < BloomEngine::kN; ++i) act += proc.engine.fieldSnapshot[(size_t) i].load (std::memory_order_relaxed);
    pad.setActivity (act / (float) BloomEngine::kN);
    pad.repaint();

    // modulated knobs need continuous repaints
    for (auto& k : knobs)
        if (proc.getModDepth (0, k->getParamIndex()) != 0.0f || proc.getModDepth (1, k->getParamIndex()) != 0.0f)
            k->repaint();

    const float lvl = proc.engine.outLevel.load();
    if (std::abs (lvl - meterLevel) > 1.0e-4f || proc.getCurrentProgram() != lastPresetShown || proc.isPresetDirty() != lastDirtyShown)
    {
        meterLevel = lvl;
        lastPresetShown = proc.getCurrentProgram();
        lastDirtyShown = proc.isPresetDirty();
        repaint (meterArea);
        repaint (presetArea.getUnion (presetPrev).getUnion (presetNext));
    }
}
