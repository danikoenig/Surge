#include "PluginEditor.h"

using namespace juce;
using namespace SurgeColours;

namespace
{
constexpr float minHz = 20.0f;
constexpr float maxHz = 20000.0f;
const String dot = String::fromUTF8 ("\xc2\xb7");
} // namespace

//==============================================================================
SweepField::SweepField (SurgeProcessor& p, int sideIndex)
    : proc (p), side (sideIndex), prefix (sideIndex == SurgeProcessor::sideRise ? "r_" : "f_")
{
    startTimerHz (30);
}

Rectangle<float> SweepField::plotArea() const
{
    const float s = scale();
    return getLocalBounds().toFloat().reduced (18.0f * s, 28.0f * s).withTrimmedBottom (2.0f * s);
}

float SweepField::hzToY (float hz) const
{
    const auto r = plotArea();
    const float pos = std::log (jlimit (minHz, maxHz, hz) / minHz) / std::log (maxHz / minHz);
    return r.getBottom() - pos * r.getHeight();
}

float SweepField::yToHz (float y) const
{
    const auto r = plotArea();
    const float pos = jlimit (0.0f, 1.0f, (r.getBottom() - y) / r.getHeight());
    return minHz * std::pow (maxHz / minHz, pos);
}

float SweepField::readParam (const String& id) const
{
    return proc.apvts.getRawParameterValue (id)->load();
}

void SweepField::writeParam (const String& id, float value)
{
    if (auto* p = proc.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void SweepField::paint (Graphics& g)
{
    SURGE_LOCALS (*th);
    const float s = scale();
    const bool rise = side == SurgeProcessor::sideRise;
    const Colour accent = surgeAccent (*th, rise);

    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (card);
    g.fillRoundedRectangle (bounds, th->radius + 3.0f);
    g.setColour (cardBorder);
    g.drawRoundedRectangle (bounds, th->radius + 3.0f, 1.2f);

    const auto r = plotArea();

    g.setFont (surgeFont (*th, 9.5f * s));
    for (float hz : { 100.0f, 1000.0f, 10000.0f })
    {
        const float y = hzToY (hz);
        g.setColour (cardBorder);
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (textDim);
        g.drawText (hz >= 1000.0f ? String ((int) (hz / 1000.0f)) + " kHz" : String ((int) hz) + " Hz",
                    Rectangle<float> (r.getX() + 4.0f * s, y - 12.0f * s, 60.0f * s, 12.0f * s),
                    Justification::left, false);
    }

    g.setColour (accent);
    g.setFont (surgeFont (*th, 13.0f * s, true));
    g.drawText (rise ? "RISE" : "FALL", Rectangle<float> (bounds.getX() + 14.0f * s, 6.0f * s, 100.0f * s, 20.0f * s),
                Justification::left, false);

    const float startHz = readParam (prefix + "start");
    const float endHz = readParam (prefix + "end");
    const float p = std::pow (4.0f, readParam (prefix + "curve"));

    const int steps = 120;
    Path gainPath;
    gainPath.startNewSubPath (r.getX(), r.getBottom());
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        const float u = std::pow (t, p);
        gainPath.lineTo (r.getX() + t * r.getWidth(), r.getBottom() - (rise ? u : 1.0f - u) * r.getHeight());
    }
    gainPath.lineTo (r.getRight(), r.getBottom());
    gainPath.closeSubPath();
    g.setColour (accent.withAlpha (0.12f));
    g.fillPath (gainPath);

    Path cutPath;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        const float hz = startHz * std::pow (endHz / startHz, std::pow (t, p));
        const float x = r.getX() + t * r.getWidth();
        if (i == 0) cutPath.startNewSubPath (x, hzToY (hz));
        else        cutPath.lineTo (x, hzToY (hz));
    }
    g.setColour (accent.withAlpha (0.25f));
    g.strokePath (cutPath, PathStrokeType (6.0f * s));
    g.setColour (accent);
    g.strokePath (cutPath, PathStrokeType (2.4f * s));

    const float hr = 7.0f * s;
    for (auto pt : { Point<float> (r.getX(), hzToY (startHz)), Point<float> (r.getRight(), hzToY (endHz)) })
    {
        g.setColour (inset);
        g.fillEllipse (pt.x - hr, pt.y - hr, hr * 2.0f, hr * 2.0f);
        g.setColour (accent);
        g.drawEllipse (pt.x - hr, pt.y - hr, hr * 2.0f, hr * 2.0f, 2.0f);
    }

    const float prog = proc.getProgress (side);
    if (prog >= 0.0f)
    {
        g.setColour (text.withAlpha (0.8f));
        g.drawVerticalLine ((int) (r.getX() + prog * r.getWidth()), r.getY(), r.getBottom());
    }
}

void SweepField::mouseDown (const MouseEvent& e)
{
    activeId = e.position.x < plotArea().getCentreX() ? prefix + "start" : prefix + "end";
    if (auto* p = proc.apvts.getParameter (activeId))
        p->beginChangeGesture();
    writeParam (activeId, yToHz (e.position.y));
}

void SweepField::mouseDrag (const MouseEvent& e)
{
    if (activeId.isNotEmpty())
        writeParam (activeId, yToHz (e.position.y));
}

void SweepField::mouseUp (const MouseEvent&)
{
    if (activeId.isNotEmpty())
        if (auto* p = proc.apvts.getParameter (activeId))
            p->endChangeGesture();
    activeId = {};
}

void SweepField::mouseDoubleClick (const MouseEvent& e)
{
    const String id = e.position.x < plotArea().getCentreX() ? prefix + "start" : prefix + "end";
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
    }
}

//==============================================================================
DragExportButton::DragExportButton (SurgeProcessor& p, int sideIndex)
    : proc (p), side (sideIndex)
{
    setMouseCursor (MouseCursor::DraggingHandCursor);
    startTimerHz (4);
}

void DragExportButton::paint (Graphics& g)
{
    SURGE_LOCALS (*th);
    const Colour accent = surgeAccent (*th, side == SurgeProcessor::sideRise);
    const float s = (float) getHeight() / 36.0f;
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (btn);
    g.fillRoundedRectangle (b, th->radius);
    g.setColour (accent.withAlpha (0.10f));
    g.fillRoundedRectangle (b, th->radius);
    g.setColour (accent.withAlpha (0.8f));
    g.drawRoundedRectangle (b, th->radius, 1.2f);
    g.setColour (btnText.withAlpha (0.92f));
    g.setFont (surgeFont (*th, 12.0f * s, true));
    g.drawText ("DRAG TO ARRANGEMENT  " + dot + "  " + proc.describe(), getLocalBounds().reduced (10), Justification::centred, true);
}

void DragExportButton::mouseDrag (const MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 5)
        return;
    dragging = true;

    const auto file = proc.exportSweep (side);
    if (file.existsAsFile())
        DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
}

//==============================================================================
SurgeEditor::SurgeEditor (SurgeProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      riseField (p, SurgeProcessor::sideRise), fallField (p, SurgeProcessor::sideFall),
      riseDrag (p, SurgeProcessor::sideRise), fallDrag (p, SurgeProcessor::sideFall)
{
    themeIndex = roundToInt (proc.apvts.getRawParameterValue ("theme")->load());
    th = &themeFor (themeIndex);
    lnf.setTheme (th);
    setLookAndFeel (&lnf);

    addAndMakeVisible (riseField);
    addAndMakeVisible (fallField);
    addAndMakeVisible (riseDrag);
    addAndMakeVisible (fallDrag);
    addAndMakeVisible (risePlay);
    addAndMakeVisible (fallPlay);
    risePlay.onClick = [this] { proc.triggerPreview (SurgeProcessor::sideRise); };
    fallPlay.onClick = [this] { proc.triggerPreview (SurgeProcessor::sideFall); };
    risePlay.setTooltip ("Play the rise (or any MIDI key below C3)");
    fallPlay.setTooltip ("Play the fall (or any MIDI key from C3 up)");

    addCombo (length, "length", "LENGTH");
    addCombo (noise, "noise", "NOISE");
    addCombo (filter, "filter", "FILTER");
    addKnob (riseCurve, "r_curve", "RISE CURVE", true);
    addKnob (fallCurve, "f_curve", "FALL CURVE", true);
    addKnob (res, "res", "RESONANCE", false);
    addKnob (width, "width", "WIDTH", false);
    addKnob (reverb, "reverb", "REVERB", false);
    addKnob (level, "level", "LEVEL", false);

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) designW / (double) designH);
    setResizeLimits (480, (int) (480.0f * designH / designW), 1280, (int) (1280.0f * designH / designW));
    setSize ((int) designW, (int) designH);

    applyTheme (themeIndex);
    startTimerHz (10);
}

SurgeEditor::~SurgeEditor()
{
    setLookAndFeel (nullptr);
}

void SurgeEditor::addKnob (Knob& k, const String& paramId, const String& text, bool bipolar)
{
    k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 16);
    k.slider.setRotaryParameters (-0.75f * MathConstants<float>::pi, 0.75f * MathConstants<float>::pi, true);
    k.slider.setMouseDragSensitivity (200);
    k.slider.getProperties().set ("bipolar", bipolar);
    k.label.setText (text, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    addAndMakeVisible (k.slider);
    addAndMakeVisible (k.label);
    k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k.slider);
    if (auto* par = proc.apvts.getParameter (paramId))
        k.slider.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
}

void SurgeEditor::addCombo (Combo& c, const String& paramId, const String& text)
{
    c.label.setText (text, dontSendNotification);
    c.label.setJustificationType (Justification::centredLeft);
    addAndMakeVisible (c.box);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    c.attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, paramId, c.box);
}

void SurgeEditor::applyTheme (int index)
{
    themeIndex = index;
    th = &themeFor (index);
    lnf.setTheme (th);
    riseField.setTheme (th);
    fallField.setTheme (th);
    riseDrag.setTheme (th);
    fallDrag.setTheme (th);

    const Colour rise = surgeAccent (*th, true), fall = surgeAccent (*th, false);
    for (auto* t : { &riseCurve, &fallCurve, &res, &width, &reverb, &level })
        t->slider.getProperties().set ("tint", (t == &fallCurve ? fall : t == &riseCurve ? rise : th->text).toString());
    for (auto* b : { &risePlay, &fallPlay })
        b->getProperties().set ("tint", (b == &fallPlay ? fall : rise).toString());
    for (auto* t : { &riseCurve, &fallCurve, &res, &width, &reverb, &level })
    {
        t->label.setColour (Label::textColourId, th->textDim);
        t->label.setFont (surgeFont (*th, 10.0f * scale, true));
    }
    for (auto* c : { &length, &noise, &filter })
    {
        c->label.setColour (Label::textColourId, th->textDim);
        c->label.setFont (surgeFont (*th, 10.0f * scale, true));
    }
    sendLookAndFeelChange();
    resized();
    repaint();
}

void SurgeEditor::timerCallback()
{
    const int want = roundToInt (proc.apvts.getRawParameterValue ("theme")->load());
    if (want != themeIndex)
        applyTheme (want);
}

void SurgeEditor::showThemeMenu()
{
    PopupMenu m;
    m.addSectionHeader ("Theme");
    const auto names = themeNames();
    for (int i = 0; i < names.size(); ++i)
        m.addItem (i + 1, names[i], true, i == themeIndex);

    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (R (330, 10, 140, 48))).withMinimumWidth (180),
                     [safe = Component::SafePointer<SurgeEditor> (this)] (int result)
    {
        if (safe == nullptr || result <= 0) return;
        if (auto* par = safe->proc.apvts.getParameter ("theme"))
        {
            par->beginChangeGesture();
            par->setValueNotifyingHost (par->convertTo0to1 ((float) (result - 1)));
            par->endChangeGesture();
        }
    });
}

void SurgeEditor::mouseDown (const MouseEvent& e)
{
    // Klick (links oder rechts) auf die Kopfzeile: Theme waehlen
    if (e.position.y < 72.0f * scale)
        showThemeMenu();
}

Rectangle<int> SurgeEditor::R (float x, float y, float w, float h) const
{
    return { roundToInt (x * scale), roundToInt (y * scale), roundToInt (w * scale), roundToInt (h * scale) };
}

void SurgeEditor::paint (Graphics& g)
{
    SURGE_LOCALS (*th);
    const auto bounds = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (bgTop, 0.0f, 0.0f, bgBottom, 0.0f, bounds.getBottom(), false));
    g.fillAll();

    // Kopfzeile wie bei den anderen Plugins: Titel gross, klein daneben "by Dani Koenig . v1.x" auf der Grundlinie
    const String byText = String::fromUTF8 ("by Dani Koenig  \xc2\xb7  v") + JucePlugin_VersionString;
    {
        const String title = "SURGE";
        const float titleSize = 52.0f * scale, spacing = th->titleSpacing * scale, smallSize = 11.0f * scale, gapW = 14.0f * scale;
        Font big (surgeFont (*th, titleSize, true)), small (surgeFont (*th, smallSize));
        float titleW = 0.0f;
        for (int i = 0; i < title.length(); ++i)
            titleW += big.getStringWidthFloat (String::charToString (title[i])) + spacing;
        titleW -= spacing;
        const float smallW = small.getStringWidthFloat (byText);
        float x = ((float) getWidth() - (titleW + gapW + smallW)) * 0.5f;

        g.setColour (text);
        g.setFont (big);
        for (int i = 0; i < title.length(); ++i)
        {
            const auto ch = String::charToString (title[i]);
            const float gw = big.getStringWidthFloat (ch);
            g.drawText (ch, Rectangle<float> (x, 8.0f * scale, gw + 4.0f, 56.0f * scale), Justification::centredLeft);
            x += gw + spacing;
        }
        x = x - spacing + gapW;
        g.setColour (textDim);
        g.setFont (small);
        g.drawText (byText, Rectangle<float> (x, 40.0f * scale, smallW + 6.0f, 16.0f * scale), Justification::centredLeft);
    }

    // Fester Rahmen wie bei den anderen Plugins, unten mit dem Eckenradius der macOS-Fenster gerundet
    if (th->frame.getAlpha() > 0)
    {
        const float fw = frameWidth(), cr = 10.0f * scale;
        const auto full = getLocalBounds().toFloat();
        Path ring;
        ring.addRoundedRectangle (full.getX(), full.getY(), full.getWidth(), full.getHeight(), cr, cr, false, false, true, true);
        ring.addRoundedRectangle (full.getX() + fw, full.getY() + fw, full.getWidth() - 2 * fw, full.getHeight() - 2 * fw,
                                  jmax (2.0f, cr - fw), jmax (2.0f, cr - fw), false, false, true, true);
        ring.setUsingNonZeroWinding (false);
        g.setColour (th->frame);
        g.fillPath (ring);
    }

    g.setColour (cardBorder);
    g.drawHorizontalLine (roundToInt (302.0f * scale), 16.0f * scale, (designW - 16.0f) * scale);
}

void SurgeEditor::resized()
{
    scale = (float) getWidth() / designW;

    riseField.setBounds (R (16, 76, 376, 172));
    fallField.setBounds (R (408, 76, 376, 172));

    risePlay.setBounds (R (16, 256, 92, 34));
    riseDrag.setBounds (R (116, 256, 276, 34));
    fallPlay.setBounds (R (408, 256, 92, 34));
    fallDrag.setBounds (R (508, 256, 276, 34));

    int y = 314;
    for (auto* c : { &length, &noise, &filter })
    {
        c->label.setBounds (R (16, (float) y, 66, 28));
        c->label.setFont (surgeFont (*th, 10.0f * scale, true));
        c->box.setBounds (R (84, (float) y, 140, 28));
        y += 40;
    }

    const float kx = 252.0f, kw = (designW - 16.0f - kx) / 6.0f;
    int i = 0;
    for (auto* k : { &riseCurve, &fallCurve, &res, &width, &reverb, &level })
    {
        const float x = kx + (float) i++ * kw;
        k->label.setBounds (R (x, 312, kw, 14));
        k->label.setFont (surgeFont (*th, 10.0f * scale, true));
        k->slider.setBounds (R (x, 326, kw, 112));
        k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, roundToInt (kw * scale), roundToInt (20.0f * scale));
    }
}
