#pragma once
// FractalBloom – UI components (knobs, choice boxes, field view, X/Y pad, LFO panel)

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace ui
{

// ------------------------------------------------------------------ palette
namespace col
{
    const juce::Colour bg        { 0xff0a0d13 };
    const juce::Colour panel     { 0xff111621 };
    const juce::Colour panelEdge { 0xff1f2635 };
    const juce::Colour track     { 0xff232b3b };
    const juce::Colour text      { 0xffc9d1e0 };
    const juce::Colour dim       { 0xff6b7488 };
    const juce::Colour bloom     { 0xffff3d8b };   // magenta
    const juce::Colour amber     { 0xffffb347 };
    const juce::Colour memory    { 0xff2fd3c7 };   // teal
    const juce::Colour lfo1      { 0xff8c7cff };   // violet
    const juce::Colour lfo2      { 0xff42e38c };   // green
    inline juce::Colour lfo (int i) { return i == 0 ? lfo1 : lfo2; }
}

inline juce::Font font (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

// Field colour map: dark -> violet -> magenta -> amber -> warm white
inline juce::Colour fieldColour (float v)
{
    const float t = juce::jlimit (0.0f, 1.0f, std::sqrt (juce::jmax (0.0f, v) * 2.4f));
    static const juce::Colour stops[] = { juce::Colour (0xff0a0d13), juce::Colour (0xff35104a), col::bloom, col::amber, juce::Colour (0xfffff1d6) };
    const float x = t * 4.0f;
    const int i = juce::jlimit (0, 3, (int) x);
    return stops[i].interpolatedWith (stops[i + 1], x - (float) i);
}

static constexpr const char* lfoDragId[2] = { "fb_lfo_1", "fb_lfo_2" };

// ------------------------------------------------------------------ Knob
class Knob : public juce::Component, public juce::DragAndDropTarget, public juce::SettableTooltipClient
{
public:
    Knob (FractalBloomProcessor& p, int paramIndex, const juce::String& label, bool alwaysShowValue = false)
        : proc (p), index (paramIndex), name (label), showValue (alwaysShowValue),
          attachment (*p.param (paramIndex), [this] (float) { repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setTooltip (label + "  (double-click: reset, Shift: fine, drag an LFO here to modulate, Alt+drag: depth)");
    }

    std::function<juce::String (float)> valueTextOverride;

    void paint (juce::Graphics& g) override
    {
        if (! isEnabled()) g.beginTransparencyLayer (0.35f);
        paintKnob (g);
        if (! isEnabled()) g.endTransparencyLayer();
    }

    void paintKnob (juce::Graphics& g)
    {
        const auto area = getLocalBounds().toFloat();
        const float labelH = big ? 17.0f : 14.0f;
        const float d = juce::jmin (area.getWidth(), area.getHeight() - labelH) - 6.0f;
        const juce::Rectangle<float> kb (area.getCentreX() - d * 0.5f, 3.0f, d, d);
        const float cx = kb.getCentreX(), cy = kb.getCentreY(), r = d * 0.5f;
        const float a0 = juce::MathConstants<float>::pi * 1.25f, a1 = juce::MathConstants<float>::pi * 2.75f;
        const float v = proc.param (index)->getValue();
        const auto angle = [&] (float x) { return a0 + (a1 - a0) * juce::jlimit (0.0f, 1.0f, x); };
        const bool modulatable = bloom::paramInfo (index).modulatable;

        // body
        g.setColour (col::panel.brighter (0.06f));
        g.fillEllipse (kb.reduced (r * 0.28f));
        g.setColour (col::panelEdge.brighter (0.3f));
        g.drawEllipse (kb.reduced (r * 0.28f), 1.0f);

        // track
        juce::Path track;
        track.addCentredArc (cx, cy, r - 3.0f, r - 3.0f, 0.0f, a0, a1, true);
        g.setColour (col::track);
        g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // value arc
        juce::Path val;
        val.addCentredArc (cx, cy, r - 3.0f, r - 3.0f, 0.0f, a0, angle (v), true);
        g.setColour (isEnabled() ? col::bloom.interpolatedWith (col::amber, v * 0.6f) : col::dim);
        g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // modulation ranges (outer rings), one per LFO
        if (modulatable)
        {
            for (int l = 0; l < 2; ++l)
            {
                const float depth = proc.getModDepth (l, index);
                if (depth == 0.0f) continue;
                const float rr = r + 1.5f + (float) l * 3.5f;
                juce::Path m;
                m.addCentredArc (cx, cy, rr, rr, 0.0f, angle (v - std::abs (depth)), angle (v + std::abs (depth)), true);
                g.setColour (col::lfo (l).withAlpha (depth > 0.0f ? 0.95f : 0.55f));
                g.strokePath (m, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            // live position
            const float live = proc.engine.modulated[(size_t) index].load();
            if (proc.getModDepth (0, index) != 0.0f || proc.getModDepth (1, index) != 0.0f || std::abs (live - v) > 0.002f)
            {
                const float la = angle (live) - juce::MathConstants<float>::halfPi;
                g.setColour (juce::Colours::white);
                g.fillEllipse (cx + (r - 3.0f) * std::cos (la) - 2.5f, cy + (r - 3.0f) * std::sin (la) - 2.5f, 5.0f, 5.0f);
            }
        }

        // pointer
        const float pa = angle (v) - juce::MathConstants<float>::halfPi;
        g.setColour (col::text);
        g.drawLine (cx + std::cos (pa) * r * 0.25f, cy + std::sin (pa) * r * 0.25f,
                    cx + std::cos (pa) * r * 0.62f, cy + std::sin (pa) * r * 0.62f, 2.0f);

        // label / value
        const bool showVal = dragging || showValue;
        g.setFont (font (big ? 13.0f : 11.0f, true));
        g.setColour (dragging ? col::amber : (dropHover ? col::lfo (dropHoverLfo) : col::text.withAlpha (0.85f)));
        auto textArea = juce::Rectangle<float> (0.0f, area.getBottom() - labelH, area.getWidth(), labelH).toNearestInt();
        g.drawFittedText (showVal ? valueText() : name, textArea, juce::Justification::centred, 1);
        if (showValue && ! dragging)
        {
            g.setColour (col::dim);
            g.setFont (font (9.5f));
            g.drawFittedText (name, juce::Rectangle<int> (0, (int) kb.getBottom() - 9, getWidth(), 10), juce::Justification::centred, 1);
        }
    }

    juce::String valueText() const
    {
        const float v = proc.param (index)->getValue();
        if (valueTextOverride) return valueTextOverride (v);
        return bloomParamText (index, v);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { showMenu(); return; }
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()) { reset(); return; }
        dragging = true;
        altDrag = e.mods.isAltDown() && lastLfo >= 0 && proc.getModDepth (lastLfo, index) != 0.0f;
        lastY = e.position.y;
        if (! altDrag) attachment.beginGesture();
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const float dy = lastY - e.position.y;
        lastY = e.position.y;
        const float sens = e.mods.isShiftDown() ? 0.0008f : 0.005f;
        if (altDrag)
        {
            proc.setModDepth (lastLfo, index, proc.getModDepth (lastLfo, index) + dy * sens);
        }
        else
        {
            const float v = juce::jlimit (0.0f, 1.0f, proc.param (index)->getValue() + dy * sens);
            attachment.setValueAsPartOfGesture (proc.param (index)->convertFrom0to1 (v));
            proc.markDirty();
        }
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging && ! altDrag) attachment.endGesture();
        dragging = false;
        altDrag = false;
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent&) override { reset(); }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const float step = (e.mods.isShiftDown() ? 0.002f : 0.02f) * (w.deltaY > 0 ? 1.0f : (w.deltaY < 0 ? -1.0f : 0.0f));
        if (step == 0.0f) return;
        attachment.setValueAsCompleteGesture (proc.param (index)->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, proc.param (index)->getValue() + step)));
        proc.markDirty();
    }

    // drag & drop of LFOs
    bool isInterestedInDragSource (const SourceDetails& d) override
    {
        return bloom::paramInfo (index).modulatable && lfoFrom (d) >= 0;
    }
    void itemDragEnter (const SourceDetails& d) override { dropHover = true; dropHoverLfo = juce::jmax (0, lfoFrom (d)); repaint(); }
    void itemDragExit (const SourceDetails&) override { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        dropHover = false;
        const int l = lfoFrom (d);
        if (l < 0) return;
        if (proc.getModDepth (l, index) == 0.0f) proc.setModDepth (l, index, 0.25f);
        lastLfo = l;
        repaint();
    }

    int getParamIndex() const { return index; }
    void setBig (bool b) { big = b; repaint(); }

private:
    static int lfoFrom (const SourceDetails& d)
    {
        const auto s = d.description.toString();
        if (s == lfoDragId[0]) return 0;
        if (s == lfoDragId[1]) return 1;
        return -1;
    }

    void reset()
    {
        attachment.setValueAsCompleteGesture (proc.param (index)->convertFrom0to1 (bloom::paramInfo (index).def01));
        proc.markDirty();
    }

    void showMenu()
    {
        juce::PopupMenu m;
        m.addItem (1, "Reset Control");
        if (bloom::paramInfo (index).modulatable)
        {
            m.addSeparator();
            for (int l = 0; l < 2; ++l)
            {
                const float d = proc.getModDepth (l, index);
                const juce::String n = "LFO " + juce::String (l + 1);
                if (d == 0.0f) m.addItem (10 + l, "Modulate with " + n);
                else
                {
                    m.addItem (20 + l, "Invert " + n + " (" + juce::String (juce::roundToInt (d * 100.0f)) + "%)");
                    m.addItem (30 + l, "Remove " + n);
                }
            }
            m.addItem (40, "Remove All Modulation", proc.getModDepth (0, index) != 0.0f || proc.getModDepth (1, index) != 0.0f);
        }
        juce::Component::SafePointer<Knob> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
        {
            if (safe == nullptr || r == 0) return;
            auto& k = *safe;
            if (r == 1) k.reset();
            else if (r >= 10 && r < 12) { k.proc.setModDepth (r - 10, k.index, 0.25f); k.lastLfo = r - 10; }
            else if (r >= 20 && r < 22) k.proc.setModDepth (r - 20, k.index, -k.proc.getModDepth (r - 20, k.index));
            else if (r >= 30 && r < 32) k.proc.setModDepth (r - 30, k.index, 0.0f);
            else if (r == 40) { k.proc.setModDepth (0, k.index, 0.0f); k.proc.setModDepth (1, k.index, 0.0f); }
            k.repaint();
        });
    }

    FractalBloomProcessor& proc;
    int index;
    juce::String name;
    bool showValue;
    juce::ParameterAttachment attachment;
    bool dragging = false, altDrag = false, dropHover = false, big = false;
    int dropHoverLfo = 0, lastLfo = -1;
    float lastY = 0.0f;
};

// ------------------------------------------------------------------ ChoiceBox (discrete params)
class ChoiceBox : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceBox (FractalBloomProcessor& p, int paramIndex, const juce::String& label)
        : proc (p), index (paramIndex), name (label),
          attachment (*p.param (paramIndex), [this] (float) { repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setTooltip (label + "  (click: list, wheel or arrows: step)");
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto box = b.removeFromTop (b.getHeight() - 14.0f).reduced (1.0f, 4.0f);
        g.setColour (col::panel.brighter (0.05f));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (hover ? col::bloom.withAlpha (0.7f) : col::panelEdge.brighter (0.25f));
        g.drawRoundedRectangle (box, 4.0f, 1.0f);
        g.setColour (col::dim);
        g.setFont (font (10.0f));
        g.drawText ("<", box.removeFromLeft (12.0f), juce::Justification::centred);
        g.drawText (">", box.removeFromRight (12.0f), juce::Justification::centred);
        g.setColour (col::text);
        g.setFont (font (11.5f, true));
        g.drawFittedText (bloomParamText (index, proc.param (index)->getValue()), box.toNearestInt(), juce::Justification::centred, 1);
        g.setColour (col::text.withAlpha (0.85f));
        g.setFont (font (11.0f));
        g.drawText (name, b, juce::Justification::centred);
    }

    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const float x = e.position.x;
        if (x < 14.0f) { step (-1); return; }
        if (x > (float) getWidth() - 14.0f) { step (1); return; }
        juce::PopupMenu m;
        const int n = steps();
        for (int i = 0; i < n; ++i)
            m.addItem (i + 1, bloomParamText (index, n > 1 ? (float) i / (float) (n - 1) : 0.0f), true, i == current());
        juce::Component::SafePointer<ChoiceBox> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
        {
            if (safe != nullptr && r > 0) safe->setIndex (r - 1);
        });
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (w.deltaY > 0) step (1);
        else if (w.deltaY < 0) step (-1);
    }

private:
    int steps() const { return bloom::paramInfo (index).steps; }
    int current() const { return bloom::map::index (proc.param (index)->getValue(), steps()); }
    void step (int d) { setIndex (juce::jlimit (0, steps() - 1, current() + d)); }
    void setIndex (int i)
    {
        const float v01 = steps() > 1 ? (float) i / (float) (steps() - 1) : 0.0f;
        attachment.setValueAsCompleteGesture (proc.param (index)->convertFrom0to1 (v01));
        proc.markDirty();
    }

    FractalBloomProcessor& proc;
    int index;
    juce::String name;
    juce::ParameterAttachment attachment;
    bool hover = false;
};

// ------------------------------------------------------------------ LED toggle (Freeze, Sync)
class LedToggle : public juce::Component
{
public:
    LedToggle (FractalBloomProcessor& p, int paramIndex, const juce::String& label, juce::Colour c)
        : proc (p), index (paramIndex), name (label), colour (c),
          attachment (*p.param (paramIndex), [this] (float) { repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        const bool on = proc.param (index)->getValue() > 0.5f;
        auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (on ? colour.withAlpha (0.22f) : col::panel.brighter (0.04f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (on ? colour : col::panelEdge.brighter (0.3f));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);
        const float d = 6.0f;
        g.setColour (on ? colour : col::dim.darker (0.3f));
        g.fillEllipse (b.getX() + 7.0f, b.getCentreY() - d * 0.5f, d, d);
        g.setColour (on ? col::text : col::dim);
        g.setFont (font (10.5f, true));
        g.drawText (name, b.withTrimmedLeft (14.0f), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent&) override
    {
        const bool on = proc.param (index)->getValue() > 0.5f;
        attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
        proc.markDirty();
    }

private:
    FractalBloomProcessor& proc;
    int index;
    juce::String name;
    juce::Colour colour;
    juce::ParameterAttachment attachment;
};

// ------------------------------------------------------------------ Field view (waterfall + memory)
class FieldView : public juce::Component
{
public:
    explicit FieldView (FractalBloomProcessor& p) : proc (p)
    {
        waterfall = juce::Image (juce::Image::RGB, kCols, bloom::BloomEngine::kN, true);
        memImg = juce::Image (juce::Image::RGB, kCols, bloom::BloomEngine::kN, true);
        clear (waterfall);
        clear (memImg);
    }

    void tick()
    {
        // scroll left by one column, write the newest column on the right
        scroll (waterfall);
        scroll (memImg);
        const int x = kCols - 1;
        const int N = bloom::BloomEngine::kN;                       // image rows
        const int cells = juce::jlimit (1, N, proc.engine.snapshotCount.load (std::memory_order_relaxed));
        for (int row = 0; row < N; ++row)
        {
            const int i = juce::jmin (cells - 1, row * cells / N);    // stretch the used cells over all rows
            const float v = proc.engine.fieldSnapshot[(size_t) i].load (std::memory_order_relaxed);
            const float m = proc.engine.memorySnapshot[(size_t) i].load (std::memory_order_relaxed);
            profile[(size_t) row] = v;
            waterfall.setPixelAt (x, N - 1 - row, fieldColour (v));
            memImg.setPixelAt (x, N - 1 - row, col::bg.interpolatedWith (col::memory, juce::jlimit (0.0f, 1.0f, m * 1.3f)));
        }
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (col::panel);
        g.fillRoundedRectangle (b, 8.0f);

        auto inner = b.reduced (10.0f);
        auto title = inner.removeFromTop (16.0f);
        g.setFont (font (11.0f, true));
        g.setColour (col::bloom);
        g.drawText ("CHEMISTRY", title, juce::Justification::centredLeft);
        g.setColour (col::memory);
        g.drawText ("MEMORY", title, juce::Justification::centredRight);
        inner.removeFromTop (4.0f);

        auto memArea = inner.removeFromBottom (38.0f);
        inner.removeFromBottom (6.0f);
        auto ridge = inner.removeFromRight (70.0f);
        inner.removeFromRight (6.0f);

        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImage (waterfall, inner, juce::RectanglePlacement::stretchToFit);
        g.drawImage (memImg, memArea, juce::RectanglePlacement::stretchToFit);

        // current profile as a glowing ridge (low partials at the bottom)
        const int N = bloom::BloomEngine::kN;
        juce::Path p;
        p.startNewSubPath (ridge.getX(), ridge.getBottom());
        for (int i = 0; i < N; ++i)
        {
            const float y = ridge.getBottom() - ridge.getHeight() * ((float) i + 0.5f) / (float) N;
            const float x = ridge.getX() + ridge.getWidth() * juce::jlimit (0.0f, 1.0f, std::sqrt (profile[(size_t) i] * 2.2f));
            p.lineTo (x, y);
        }
        p.lineTo (ridge.getX(), ridge.getY());
        p.closeSubPath();
        g.setGradientFill (juce::ColourGradient (col::bloom.withAlpha (0.25f), ridge.getX(), 0.0f, col::amber.withAlpha (0.9f), ridge.getRight(), 0.0f, false));
        g.fillPath (p);
        g.setColour (col::amber.withAlpha (0.8f));
        g.strokePath (p, juce::PathStrokeType (1.0f));

        g.setColour (col::panelEdge);
        g.drawRoundedRectangle (inner.expanded (1.0f), 3.0f, 1.0f);
        g.drawRoundedRectangle (memArea.expanded (1.0f), 3.0f, 1.0f);
        g.setFont (font (9.5f));
        g.setColour (col::dim);
        g.drawText ("high", inner.withTrimmedLeft (4.0f).withHeight (12.0f), juce::Justification::topLeft);
        g.drawText ("low partials", inner.withTrimmedLeft (4.0f).removeFromBottom (12.0f), juce::Justification::bottomLeft);
    }

private:
    static constexpr int kCols = 300;

    static void clear (juce::Image& img)
    {
        juce::Graphics g (img);
        g.fillAll (col::bg);
    }
    static void scroll (juce::Image& img)
    {
        img.moveImageSection (0, 0, 1, 0, img.getWidth() - 1, img.getHeight());
    }

    FractalBloomProcessor& proc;
    juce::Image waterfall, memImg;
    std::array<float, bloom::BloomEngine::kN> profile {};
};

// ------------------------------------------------------------------ X/Y pad (Morph / Growth)
class XYPad : public juce::Component, public juce::DragAndDropTarget
{
public:
    explicit XYPad (FractalBloomProcessor& p)
        : proc (p),
          attX (*p.param (bloom::pMorph), [this] (float) { repaint(); }, nullptr),
          attY (*p.param (bloom::pGrowth), [this] (float) { repaint(); }, nullptr)
    {
        attX.sendInitialUpdate();
        attY.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (col::bg);
        g.fillRoundedRectangle (b, 6.0f);

        // region bands for MORPH
        const char* names[] = { "WAVES", "SPOTS", "CORAL", "AMORPH", "FROZEN", "LIFE" };
        for (int i = 0; i < 6; ++i)
        {
            // band i is centred on the position where regime i is reached exactly
            const float c = (float) i / 5.0f, w = b.getWidth() / 5.0f;
            auto band = juce::Rectangle<float> (b.getX() + b.getWidth() * c - w * 0.5f, b.getY(), w, b.getHeight()).getIntersection (b);
            g.setColour (col::bloom.withAlpha (0.02f + 0.025f * (float) (i % 2)));
            g.fillRect (band);
            g.setColour (col::dim.withAlpha (0.8f));
            g.setFont (font (9.0f, true));
            g.drawText (names[i], band.removeFromBottom (16.0f), juce::Justification::centred);
        }
        // grid
        g.setColour (col::panelEdge);
        for (int i = 0; i < 5; ++i)
        {
            const float x = b.getX() + b.getWidth() * ((float) i + 0.5f) / 5.0f;
            g.drawVerticalLine ((int) x, b.getY(), b.getBottom());
        }
        for (int i = 1; i < 4; ++i)
            g.drawHorizontalLine ((int) (b.getY() + b.getHeight() * (float) i / 4.0f), b.getX(), b.getRight());

        g.setFont (font (9.0f));
        g.setColour (col::dim);
        g.drawText ("DENSE", b.reduced (6.0f, 4.0f), juce::Justification::topLeft);
        g.drawText ("FRAGILE", b.reduced (6.0f, 20.0f), juce::Justification::bottomLeft);

        // modulated position (ghost) and real puck
        const auto toPt = [&] (float x, float y) { return juce::Point<float> (b.getX() + x * b.getWidth(), b.getBottom() - y * b.getHeight()); };
        const float vx = proc.param (bloom::pMorph)->getValue(), vy = proc.param (bloom::pGrowth)->getValue();
        const float mx = proc.engine.modulated[(size_t) bloom::pMorph].load(), my = proc.engine.modulated[(size_t) bloom::pGrowth].load();
        const auto pt = toPt (vx, vy), mp = toPt (mx, my);
        if (pt.getDistanceFrom (mp) > 1.5f)
        {
            g.setColour (col::text.withAlpha (0.35f));
            g.drawLine ({ pt, mp }, 1.0f);
            g.setColour (col::text.withAlpha (0.8f));
            g.fillEllipse (mp.x - 3.0f, mp.y - 3.0f, 6.0f, 6.0f);
        }
        const float act = juce::jlimit (0.0f, 1.0f, activity * 6.0f);
        g.setColour (col::bloom.withAlpha (0.18f + 0.3f * act));
        g.fillEllipse (pt.x - 16.0f, pt.y - 16.0f, 32.0f, 32.0f);
        g.setColour (col::amber);
        g.fillEllipse (pt.x - 6.0f, pt.y - 6.0f, 12.0f, 12.0f);
        g.setColour (col::bg);
        g.drawEllipse (pt.x - 6.0f, pt.y - 6.0f, 12.0f, 12.0f, 1.5f);

        g.setColour (dropHover ? col::lfo (dropLfo) : col::panelEdge.brighter (0.2f));
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, dropHover ? 2.0f : 1.0f);
    }

    void setActivity (float a) { activity = a; }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        attX.beginGesture(); attY.beginGesture();
        setFrom (e.position);
    }
    void mouseDrag (const juce::MouseEvent& e) override { setFrom (e.position); }
    void mouseUp (const juce::MouseEvent&) override { attX.endGesture(); attY.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        attX.setValueAsCompleteGesture (bloom::paramInfo (bloom::pMorph).def01);
        attY.setValueAsCompleteGesture (bloom::paramInfo (bloom::pGrowth).def01);
    }

    // dropping an LFO on the pad modulates the axis closest to where it lands (left/right half -> Morph, top/bottom -> Growth)
    bool isInterestedInDragSource (const SourceDetails& d) override { return lfoFrom (d) >= 0; }
    void itemDragEnter (const SourceDetails& d) override { dropHover = true; dropLfo = juce::jmax (0, lfoFrom (d)); repaint(); }
    void itemDragExit (const SourceDetails&) override { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails& d) override
    {
        dropHover = false;
        const int l = lfoFrom (d);
        if (l < 0) return;
        const auto pos = d.localPosition.toFloat();
        const float dx = std::abs (pos.x / (float) getWidth() - 0.5f), dy = std::abs (pos.y / (float) getHeight() - 0.5f);
        const int target = dx >= dy ? bloom::pMorph : bloom::pGrowth;
        if (proc.getModDepth (l, target) == 0.0f) proc.setModDepth (l, target, 0.2f);
        repaint();
    }

private:
    static int lfoFrom (const SourceDetails& d)
    {
        const auto s = d.description.toString();
        return s == lfoDragId[0] ? 0 : (s == lfoDragId[1] ? 1 : -1);
    }
    void setFrom (juce::Point<float> p)
    {
        const float x = juce::jlimit (0.0f, 1.0f, p.x / (float) getWidth());
        const float y = juce::jlimit (0.0f, 1.0f, 1.0f - p.y / (float) getHeight());
        attX.setValueAsPartOfGesture (x);
        attY.setValueAsPartOfGesture (y);
        proc.markDirty();
    }

    FractalBloomProcessor& proc;
    juce::ParameterAttachment attX, attY;
    float activity = 0.0f;
    bool dropHover = false;
    int dropLfo = 0;
};

// ------------------------------------------------------------------ LFO panel
class LfoPanel : public juce::Component
{
public:
    LfoPanel (FractalBloomProcessor& p, int lfoIndex)
        : proc (p), l (lfoIndex),
          rate (p, l == 0 ? bloom::pLfo1Rate : bloom::pLfo2Rate, "Rate", true),
          shape (p, l == 0 ? bloom::pLfo1Shape : bloom::pLfo2Shape, "Shape"),
          sync (p, l == 0 ? bloom::pLfo1Sync : bloom::pLfo2Sync, "SYNC", col::lfo (lfoIndex))
    {
        const int syncP = l == 0 ? bloom::pLfo1Sync : bloom::pLfo2Sync;
        rate.valueTextOverride = [this, syncP] (float v)
        {
            if (proc.param (syncP)->getValue() > 0.5f) return juce::String (bloom::map::syncName (bloom::map::syncIndex (v)));
            return juce::String (bloom::map::lfoHz (v), 2) + " Hz";
        };
        addAndMakeVisible (rate);
        addAndMakeVisible (shape);
        addAndMakeVisible (sync);
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (8);
        auto top = b.removeFromTop (22);
        handle = top.removeFromLeft (70);
        sync.setBounds (top.removeFromRight (62));
        b.removeFromTop (4);
        wave = b.removeFromTop (30);
        b.removeFromTop (4);
        rate.setBounds (b.removeFromLeft (64));
        b.removeFromLeft (4);
        shape.setBounds (b.withTrimmedTop (juce::jmax (0, b.getHeight() - 44)).withHeight (40));
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (col::panel);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (col::panelEdge);
        g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

        // drag handle
        const auto c = col::lfo (l);
        auto h = handle.toFloat();
        g.setColour (c.withAlpha (hoverHandle ? 0.35f : 0.2f));
        g.fillRoundedRectangle (h, 11.0f);
        g.setColour (c);
        g.drawRoundedRectangle (h.reduced (0.5f), 11.0f, 1.2f);
        g.setFont (font (11.0f, true));
        g.drawText ("LFO " + juce::String (l + 1), h, juce::Justification::centred);

        // wave display with moving dot
        auto w = wave.toFloat();
        g.setColour (col::bg);
        g.fillRoundedRectangle (w, 4.0f);
        const int shapeIdx = bloom::map::index (proc.param (l == 0 ? bloom::pLfo1Shape : bloom::pLfo2Shape)->getValue(), 5);
        juce::Path p;
        for (int i = 0; i <= 60; ++i)
        {
            const float ph = (float) i / 60.0f;
            float y;
            switch (shapeIdx)
            {
                case 0: y = std::sin (ph * juce::MathConstants<float>::twoPi); break;
                case 1: y = 1.0f - 4.0f * std::abs (ph - 0.5f); break;
                case 2: y = 2.0f * ph - 1.0f; break;
                case 3: y = ph < 0.5f ? 1.0f : -1.0f; break;
                default: { const float steps[] = { 0.3f, -0.7f, 0.9f, -0.2f, 0.5f, -0.9f }; y = steps[juce::jmin (5, (int) (ph * 6.0f))]; }
            }
            const float x = w.getX() + 4.0f + (w.getWidth() - 8.0f) * ph;
            const float yy = w.getCentreY() - y * (w.getHeight() * 0.38f);
            if (i == 0) p.startNewSubPath (x, yy); else p.lineTo (x, yy);
        }
        g.setColour (c.withAlpha (0.8f));
        g.strokePath (p, juce::PathStrokeType (1.4f));
        const float out = proc.engine.lfoOut[(size_t) l].load();
        g.setColour (juce::Colours::white);
        g.fillEllipse (w.getRight() - 10.0f, w.getCentreY() - out * (w.getHeight() * 0.38f) - 3.0f, 6.0f, 6.0f);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const bool h = handle.contains (e.getPosition());
        if (h != hoverHandle) { hoverHandle = h; repaint(); }
        setMouseCursor (h ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { hoverHandle = false; repaint(); }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! handle.contains (e.getMouseDownPosition())) return;
        if (auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor (this))
            if (! dnd->isDragAndDropActive())
            {
                juce::Image img (juce::Image::ARGB, handle.getWidth(), handle.getHeight(), true);
                {
                    juce::Graphics g (img);
                    g.setColour (col::lfo (l).withAlpha (0.85f));
                    g.fillRoundedRectangle (img.getBounds().toFloat(), 11.0f);
                    g.setColour (col::bg);
                    g.setFont (font (11.0f, true));
                    g.drawText ("LFO " + juce::String (l + 1), img.getBounds(), juce::Justification::centred);
                }
                dnd->startDragging (lfoDragId[l], this, juce::ScaledImage (img));
            }
    }

    void tick() { repaint (wave); rate.repaint(); }

private:
    FractalBloomProcessor& proc;
    int l;
    Knob rate;
    ChoiceBox shape;
    LedToggle sync;
    juce::Rectangle<int> handle, wave;
    bool hoverHandle = false;
};

} // namespace ui
