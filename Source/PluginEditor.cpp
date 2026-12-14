#include "PluginEditor.h"

using namespace bloom;

namespace
{
    constexpr int kWidth = 1060;
    constexpr int kSimpleHeight = 556, kAdvancedHeight = 836;
    constexpr int kCell = 56, kBoxW = 76, kBig = 86;

    class BloomLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        BloomLookAndFeel()
        {
            setColour (juce::TextButton::buttonColourId, ui::col::panel.brighter (0.05f));
            setColour (juce::TextButton::buttonOnColourId, ui::col::bloom.withAlpha (0.35f));
            setColour (juce::TextButton::textColourOffId, ui::col::text);
            setColour (juce::TextButton::textColourOnId, ui::col::text);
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
            const bool on = b.getToggleState();
            g.setColour (down || on ? ui::col::bloom.withAlpha (0.30f) : (over ? ui::col::panel.brighter (0.15f) : ui::col::panel.brighter (0.05f)));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (over || on ? ui::col::bloom.withAlpha (0.85f) : ui::col::panelEdge.brighter (0.3f));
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
    addAndMakeVisible (lfo1);
    addAndMakeVisible (lfo2);
    addAndMakeVisible (mainKnob);
    addChildComponent (freeze);

    // macros (always visible)
    for (auto [prm, name] : { std::pair<int, const char*> { pLife, "LIFE" }, { pBright, "BRIGHT" }, { pSpace, "SPACE" }, { pChaos, "CHAOS" } })
        addKnob (prm, name)->setBig (true);
    addBox (pEngine, "Engine");
    addBox (pPulse, "Pulse");
    addKnob (pMorph, "Morph");
    addKnob (pGrowth, "Growth");

    // details: FIELD
    for (auto [prm, name] : { std::pair<int, const char*> { pSpeed, "Speed" }, { pDiffusion, "Diffusion" }, { pFade, "Fade" },
                              { pDrift, "Drift" }, { pGravity, "Gravity" }, { pSeed, "Seed" }, { pOnset, "Onset" } })
        addKnob (prm, name);
    // MEMORY
    addKnob (pWrite, "Write");
    addKnob (pMemory, "Memory");
    addBox (pMode, "Mode");
    addBox (pRoot, "Root");
    // FX
    addKnob (pDrive, "Drive");
    addKnob (pReverb, "Reverb");
    addKnob (pSize, "Size");
    // TONE
    for (auto [prm, name] : { std::pair<int, const char*> { pTilt, "Tilt" }, { pSpread, "Spread" }, { pRing, "Ring" },
                              { pBuzz, "Buzz" }, { pBond, "Bond" } })
        addKnob (prm, name);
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

    diceButton.setTooltip ("Random sound within musical limits");
    reseedButton.setTooltip ("Plant new seeds into the field");
    clearButton.setTooltip ("Clear field and memory");
    detailsButton.setTooltip ("Show or hide all detail controls");
    diceButton.onClick = [this] { proc.randomise(); repaint(); };
    reseedButton.onClick = [this] { proc.engine.seedRequest = 1; };
    clearButton.onClick = [this] { proc.engine.clearRequest = 1; };
    detailsButton.setClickingTogglesState (true);
    detailsButton.onClick = [this] { setAdvanced (detailsButton.getToggleState()); };
    for (auto* b : { &diceButton, &reseedButton, &clearButton, &detailsButton }) addAndMakeVisible (*b);

    setAdvanced (false);
    updateEngineDependentControls();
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
    boxParams.push_back (param);
    addAndMakeVisible (*boxes.back());
    return boxes.back().get();
}

juce::Component* FractalBloomEditor::knob (int param) const
{
    for (auto& k : knobs) if (k->getParamIndex() == param) return k.get();
    jassertfalse;
    return nullptr;
}

juce::Component* FractalBloomEditor::box (int param) const
{
    for (size_t i = 0; i < boxParams.size(); ++i) if (boxParams[i] == param) return boxes[i].get();
    jassertfalse;
    return nullptr;
}

void FractalBloomEditor::setAdvanced (bool shouldShow)
{
    advanced = shouldShow;
    detailsButton.setToggleState (shouldShow, juce::dontSendNotification);
    const int detailParams[] = { pSpeed, pDiffusion, pFade, pDrift, pGravity, pSeed, pOnset, pWrite, pMemory, pDrive, pReverb, pSize,
                                 pTilt, pSpread, pRing, pBuzz, pBond, pAttack, pDecay, pSustain, pRelease, pDetune, pWidth, pNoise };
    for (int prm : detailParams) knob (prm)->setVisible (shouldShow);
    for (int prm : { (int) pMode, (int) pRoot, (int) pPartials, (int) pOctave, (int) pUnison }) box (prm)->setVisible (shouldShow);
    freeze.setVisible (shouldShow);
    setSize (kWidth, shouldShow ? kAdvancedHeight : kSimpleHeight);
    resized();
    repaint();
}

void FractalBloomEditor::updateEngineDependentControls()
{
    const bool morph = map::morphogenEngine (proc.param (pEngine)->getValue());
    lastMorphEngine = morph;
    for (int prm : { (int) pSpread, (int) pRing, (int) pFade, (int) pOnset }) knob (prm)->setEnabled (morph);
    knob (pBond)->setEnabled (! morph);
    box (pPartials)->setEnabled (! morph);
}

// ------------------------------------------------------------------ layout
void FractalBloomEditor::resized()
{
    auto b = getLocalBounds().reduced (16, 0);

    headerArea = b.removeFromTop (58);
    {
        auto h = headerArea.reduced (0, 10);
        meterArea = h.removeFromRight (10).reduced (0, 2);
        h.removeFromRight (6);
        mainKnob.setBounds (h.removeFromRight (58).withSizeKeepingCentre (58, 52));
        h.removeFromRight (10);
        detailsButton.setBounds (h.removeFromRight (74).withSizeKeepingCentre (74, 26));
        h.removeFromRight (6);
        clearButton.setBounds (h.removeFromRight (58).withSizeKeepingCentre (58, 26));
        h.removeFromRight (6);
        reseedButton.setBounds (h.removeFromRight (66).withSizeKeepingCentre (66, 26));
        h.removeFromRight (6);
        diceButton.setBounds (h.removeFromRight (52).withSizeKeepingCentre (52, 26));

        presetArea = juce::Rectangle<int> (0, 0, 300, 30).withCentre ({ 16 + 220 + 160, headerArea.getCentreY() });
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
        auto k = knobsRow.withSizeKeepingCentre (2 * kCell + 60, 62);
        knob (pMorph)->setBounds (k.removeFromLeft (kCell));
        knob (pGrowth)->setBounds (k.removeFromRight (kCell));
    }
    b.removeFromTop (10);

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

    // row M: macros + engine/pulse + LFOs
    auto rowM = b.removeFromTop (150);
    secMacros = rowM.removeFromLeft (4 * kBig + kBoxW + 60);
    rowM.removeFromLeft (10);
    const int lfoW = (rowM.getWidth() - 10) / 2;
    lfo1.setBounds (rowM.removeFromLeft (lfoW));
    rowM.removeFromLeft (10);
    lfo2.setBounds (rowM);
    {
        auto r = secMacros.reduced (8, 0);
        r.removeFromTop (24);
        r.removeFromBottom (8);
        auto boxesCol = r.removeFromRight (kBoxW);
        box (pEngine)->setBounds (boxesCol.removeFromTop (boxesCol.getHeight() / 2).withSizeKeepingCentre (kBoxW, 44));
        box (pPulse)->setBounds (boxesCol.withSizeKeepingCentre (kBoxW, 44));
        r.removeFromRight (8);
        const int w = r.getWidth() / 4;
        for (int prm : { (int) pLife, (int) pBright, (int) pSpace, (int) pChaos })
            knob (prm)->setBounds (r.removeFromLeft (w).withSizeKeepingCentre (kBig, juce::jmin (r.getHeight(), 112)));
    }

    if (! advanced) { secField = secMemory = secFx = secTone = secVoice = {}; return; }

    b.removeFromTop (10);

    // row B: FIELD | MEMORY | FX
    auto rowB = b.removeFromTop (128);
    secField = rowB.removeFromLeft (7 * kCell + 60);
    rowB.removeFromLeft (10);
    secMemory = rowB.removeFromLeft (2 * kCell + 2 * kBoxW + 40);
    rowB.removeFromLeft (10);
    secFx = rowB;
    place (secField, { { knob (pSpeed), kCell }, { knob (pDiffusion), kCell }, { knob (pFade), kCell }, { knob (pDrift), kCell },
                       { knob (pGravity), kCell }, { knob (pSeed), kCell }, { knob (pOnset), kCell } });
    freeze.setBounds (secField.getRight() - 84, secField.getY() + 5, 76, 18);
    place (secMemory, { { knob (pWrite), kCell }, { knob (pMemory), kCell }, { box (pMode), kBoxW }, { box (pRoot), kBoxW } });
    place (secFx, { { knob (pDrive), kCell }, { knob (pReverb), kCell }, { knob (pSize), kCell } });

    b.removeFromTop (10);

    // row C: TONE | VOICE
    auto rowC = b.removeFromTop (128);
    secTone = rowC.removeFromLeft (5 * kCell + 2 * kBoxW + 50);
    rowC.removeFromLeft (10);
    secVoice = rowC;
    place (secTone, { { knob (pTilt), kCell }, { knob (pSpread), kCell }, { knob (pRing), kCell }, { knob (pBuzz), kCell },
                      { knob (pBond), kCell }, { box (pPartials), kBoxW }, { box (pOctave), kBoxW } });
    place (secVoice, { { knob (pAttack), kCell }, { knob (pDecay), kCell }, { knob (pSustain), kCell }, { knob (pRelease), kCell },
                       { box (pUnison), kBoxW }, { knob (pDetune), kCell }, { knob (pWidth), kCell }, { knob (pNoise), kCell } });
}

// ------------------------------------------------------------------ painting
void FractalBloomEditor::drawSection (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title, juce::Colour accent) const
{
    if (area.isEmpty()) return;
    auto r = area.toFloat();
    g.setColour (ui::col::panel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (ui::col::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (r.getX() + 10.0f, r.getY() + 10.0f, 3.0f, 10.0f, 1.5f);
    g.setColour (ui::col::text.withAlpha (0.9f));
    g.setFont (ui::font (11.0f, true));
    g.drawText (title, (int) r.getX() + 18, (int) r.getY() + 6, 260, 18, juce::Justification::centredLeft);
}

void FractalBloomEditor::paint (juce::Graphics& g)
{
    g.fillAll (ui::col::bg);
    g.setGradientFill (juce::ColourGradient (ui::col::bloom.withAlpha (0.10f), 0.0f, 0.0f, ui::col::bg.withAlpha (0.0f), 0.0f, 90.0f, false));
    g.fillRect (getLocalBounds().removeFromTop (90));

    auto h = headerArea;
    g.setFont (ui::font (24.0f, true));
    g.setGradientFill (juce::ColourGradient (ui::col::bloom, (float) h.getX(), 0.0f, ui::col::amber, (float) h.getX() + 190.0f, 0.0f, false));
    g.drawText ("FractalBloom", h.withWidth (200).withTrimmedBottom (10), juce::Justification::centredLeft);
    g.setFont (ui::font (10.0f));
    g.setColour (ui::col::dim);
    g.drawText ("by Fractaluc  v" JucePlugin_VersionString, h.getX() + 2, h.getBottom() - 16, 200, 12, juce::Justification::centredLeft);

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
        juce::String name = proc.getCurrentPresetName();
        if (proc.isPresetDirty()) name << " *";
        auto pa = presetArea;
        g.setColour (ui::col::amber.withAlpha (0.8f));
        g.setFont (ui::font (9.5f, true));
        g.drawText (proc.getCurrentPresetCategory().toUpperCase(), pa.removeFromLeft (72), juce::Justification::centredLeft);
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

    drawSection (g, padSection, "MORPH  /  GROWTH", ui::col::amber);
    drawSection (g, secMacros, "MACROS", ui::col::bloom);
    drawSection (g, secField, "FIELD", ui::col::bloom);
    drawSection (g, secMemory, "MEMORY", ui::col::memory);
    drawSection (g, secFx, "FX", ui::col::amber);
    drawSection (g, secTone, "TONE", ui::col::amber);
    drawSection (g, secVoice, "VOICE", ui::col::bloom);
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
    const int cur = juce::jmax (0, proc.getCurrentProgram());
    proc.loadPreset ((cur + delta + n) % n);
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
        juce::PopupMenu sub;
        for (int i = 0; i < (int) list.size(); ++i)
            if (c == list[(size_t) i].category)
                sub.addItem (i + 1, list[(size_t) i].name, true, i == proc.getCurrentProgram());
        menu.addSubMenu (c, sub);
    }

    const auto userFiles = proc.getUserPresets();
    juce::PopupMenu userMenu;
    for (int i = 0; i < userFiles.size(); ++i)
        userMenu.addItem (10000 + i, userFiles[i].getFileNameWithoutExtension());
    if (userFiles.isEmpty()) userMenu.addItem (-1, "(no user presets yet)", false);
    menu.addSeparator();
    menu.addSubMenu ("User", userMenu);
    menu.addSeparator();
    menu.addItem (20001, "Save Preset...");
    menu.addItem (20002, "Open Preset Folder");

    juce::Component::SafePointer<FractalBloomEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (presetArea)), [safe, userFiles] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& ed = *safe;
        if (r < 10000) ed.proc.loadPreset (r - 1);
        else if (r < 20000) { if (r - 10000 < userFiles.size()) ed.proc.loadUserPreset (userFiles[r - 10000]); }
        else if (r == 20001) ed.savePresetAs();
        else if (r == 20002) FractalBloomProcessor::userPresetFolder().startAsProcess();
        ed.repaint();
    });
}

void FractalBloomEditor::savePresetAs()
{
    auto start = FractalBloomProcessor::userPresetFolder().getChildFile (proc.getCurrentPresetName() + ".fbpreset");
    chooser = std::make_unique<juce::FileChooser> ("Save FractalBloom preset", start, "*.fbpreset");
    juce::Component::SafePointer<FractalBloomEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto f = fc.getResult();
        if (f != juce::File()) safe->proc.saveUserPreset (f);
        safe->repaint();
    });
}

void FractalBloomEditor::timerCallback()
{
    field.tick();
    lfo1.tick();
    lfo2.tick();

    float act = 0.0f;
    const int cells = juce::jmax (1, proc.engine.snapshotCount.load());
    for (int i = 0; i < cells; ++i) act += proc.engine.fieldSnapshot[(size_t) i].load (std::memory_order_relaxed);
    pad.setActivity (act / (float) cells);
    pad.repaint();

    for (auto& k : knobs)
    {
        const int prm = k->getParamIndex();
        if (proc.getModDepth (0, prm) != 0.0f || proc.getModDepth (1, prm) != 0.0f
            || std::abs (proc.engine.modulated[(size_t) prm].load() - proc.param (prm)->getValue()) > 0.002f)
            k->repaint();
    }

    if (map::morphogenEngine (proc.param (pEngine)->getValue()) != lastMorphEngine)
        updateEngineDependentControls();

    const float lvl = proc.engine.outLevel.load();
    const auto presetName = proc.getCurrentPresetName();
    if (std::abs (lvl - meterLevel) > 1.0e-4f || presetName != lastPresetShown || proc.isPresetDirty() != lastDirtyShown)
    {
        meterLevel = lvl;
        lastPresetShown = presetName;
        lastDirtyShown = proc.isPresetDirty();
        repaint (meterArea);
        repaint (presetArea.getUnion (presetPrev).getUnion (presetNext));
    }
}
