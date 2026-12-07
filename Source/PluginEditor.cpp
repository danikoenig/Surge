#include "PluginEditor.h"

using namespace juce;
using namespace SurgeColours;

namespace
{
const String dot = String::fromUTF8 ("\xc2\xb7");
const char* sideNames[] = { "RISE", "FALL" };
} // namespace

//==============================================================================
SweepField::SweepField (SurgeProcessor& p, int sideIndex)
    : proc (p), side (sideIndex), prefix (SurgeProcessor::prefixFor (sideIndex))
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
    const float pos = std::log (jlimit (20.0f, 20000.0f, hz) / 20.0f) / std::log (1000.0f);
    return r.getBottom() - pos * r.getHeight();
}

float SweepField::yToHz (float y) const
{
    const auto r = plotArea();
    const float pos = jlimit (0.0f, 1.0f, (r.getBottom() - y) / r.getHeight());
    return 20.0f * std::pow (1000.0f, pos);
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
    const Colour accent = surgeAccent (*th, side);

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
    g.drawText (sideNames[side], Rectangle<float> (bounds.getX() + 14.0f * s, 6.0f * s, 100.0f * s, 20.0f * s),
                Justification::left, false);

    const float startHz = readParam (prefix + "start");
    const float endHz = readParam (prefix + "end");
    const float p = std::pow (4.0f, readParam (prefix + "curve"));

    const int steps = 120;
    Path gainPath, cutPath;
    gainPath.startNewSubPath (r.getX(), r.getBottom());
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / (float) steps;
        const float u = std::pow (t, p);
        const float x = r.getX() + t * r.getWidth();
        gainPath.lineTo (x, r.getBottom() - (rise ? u : 1.0f - u) * r.getHeight());
        const float hz = startHz * std::pow (endHz / startHz, u);
        if (i == 0) cutPath.startNewSubPath (x, hzToY (hz));
        else        cutPath.lineTo (x, hzToY (hz));
    }
    gainPath.lineTo (r.getRight(), r.getBottom());
    gainPath.closeSubPath();
    g.setColour (accent.withAlpha (0.12f));
    g.fillPath (gainPath);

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
    const Colour accent = surgeAccent (*th, side);
    const float s = (float) getHeight() / 36.0f;
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (btn);
    g.fillRoundedRectangle (b, th->radius);
    g.setColour (accent.withAlpha (0.10f));
    g.fillRoundedRectangle (b, th->radius);
    g.setColour (accent.withAlpha (0.8f));
    g.drawRoundedRectangle (b, th->radius, 1.2f);
    g.setColour (btnText.withAlpha (0.92f));
    g.setFont (surgeFont (*th, 11.0f * s, true));
    g.drawText ("DRAG  " + dot + "  " + proc.describe (side), getLocalBounds().reduced (8), Justification::centred, true);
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

    for (auto* c : std::initializer_list<Component*> { &riseField, &fallField, &riseDrag, &fallDrag, &risePlay, &fallPlay })
        addAndMakeVisible (*c);

    risePlay.onClick = [this] { proc.triggerPreview (SurgeProcessor::sideRise); };
    fallPlay.onClick = [this] { proc.triggerPreview (SurgeProcessor::sideFall); };
    risePlay.setTooltip ("Play the rise (or any MIDI key below C3)");
    fallPlay.setTooltip ("Play the fall (or any MIDI key from C3 up)");

    addCombo (lengthC[0], "r_length", "LENGTH");
    addCombo (lengthC[1], "f_length", "LENGTH");
    addCurve (curveK[0], "r_curve", "CURVE");
    addCurve (curveK[1], "f_curve", "CURVE");
    addCombo (noiseC, "noise", "NOISE");
    addCombo (filterC, "filter", "FILTER");
    addKnob (res, "res", "RESONANCE", false);
    addKnob (width, "width", "WIDTH", false);
    addKnob (dj, "dj", "COLOR", true);
    colourLow.setText ("LOW", dontSendNotification);
    colourHigh.setText ("HI", dontSendNotification);
    colourLow.setJustificationType (Justification::centredLeft);
    colourHigh.setJustificationType (Justification::centredRight);
    colourLow.setInterceptsMouseClicks (false, false);
    colourHigh.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (colourLow);
    addAndMakeVisible (colourHigh);
    addKnob (level, "level", "LEVEL", false);

    // Color (DJ-Filter): links Lowpass, Mitte aus, rechts Highpass
    dj.slider.textFromValueFunction = [] (double v)
    {
        if (std::abs (v) < 0.02) return String ("OFF");
        return String (v < 0.0 ? "LP " : "HP ") + String (roundToInt (std::abs (v) * 100.0));
    };
    dj.slider.valueFromTextFunction = [] (const String& t)
    {
        const double n = t.getDoubleValue() / 100.0;
        return t.containsIgnoreCase ("lp") ? -std::abs (n) : t.containsIgnoreCase ("hp") ? std::abs (n) : n;
    };
    dj.slider.updateText();
    dj.slider.setTooltip ("Color: left = lowpass (duller), middle = off, right = highpass (less bass). Baked into the file");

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

void SurgeEditor::addCurve (Knob& k, const String& paramId, const String& text)
{
    k.slider.setSliderStyle (Slider::LinearHorizontal);
    k.slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    k.slider.getProperties().set ("bipolar", true);
    k.label.setText (text, dontSendNotification);
    k.label.setJustificationType (Justification::centredLeft);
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
    for (auto* f : { &riseField, &fallField })
        f->setTheme (th);
    for (auto* d : { &riseDrag, &fallDrag })
        d->setTheme (th);

    for (int i = 0; i < 2; ++i)
        curveK[i].slider.getProperties().set ("tint", surgeAccent (*th, i).toString());
    risePlay.getProperties().set ("tint", surgeAccent (*th, 0).toString());
    fallPlay.getProperties().set ("tint", surgeAccent (*th, 1).toString());
    for (auto* k : { &res, &width, &dj, &level })
        k->slider.getProperties().set ("tint", th->text.toString());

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

    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (R (320, 10, 160, 48))).withMinimumWidth (180),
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
    g.drawHorizontalLine (roundToInt (330.0f * scale), 16.0f * scale, (designW - 16.0f) * scale);
}

void SurgeEditor::resized()
{
    scale = (float) getWidth() / designW;

    const float cw = 376.0f, x1 = 408.0f;
    auto fitLabel = [this] (Label& l) { l.setFont (surgeFont (*th, 10.0f * scale, true)); l.setColour (Label::textColourId, th->textDim); };

    SweepField* fields[] = { &riseField, &fallField };
    DragExportButton* drags[] = { &riseDrag, &fallDrag };
    TextButton* plays[] = { &risePlay, &fallPlay };
    for (int i = 0; i < 2; ++i)
    {
        const float x0 = i == 0 ? 16.0f : x1;
        fields[i]->setBounds (R (x0, 76, cw, 150));
        plays[i]->setBounds (R (x0, 234, 100, 34));
        drags[i]->setBounds (R (x0 + 108, 234, cw - 108, 34));

        lengthC[i].label.setBounds (R (x0, 278, 130, 14));
        lengthC[i].box.setBounds (R (x0, 294, 130, 26));
        fitLabel (lengthC[i].label);

        curveK[i].label.setBounds (R (x0 + 148, 294, 46, 26));
        fitLabel (curveK[i].label);
        curveK[i].slider.setBounds (R (x0 + 196, 294, cw - 196, 26));
    }

    // Globale Reihe: Noise, Filter, Resonance, Width, Color, Level
    const float kw = (designW - 32.0f) / 6.0f;
    auto cell = [&] (int k) { return 16.0f + (float) k * kw; };
    noiseC.label.setBounds (R (cell (0) + 12, 340, kw - 24, 14));
    noiseC.box.setBounds (R (cell (0) + 12, 376, kw - 24, 28));
    filterC.label.setBounds (R (cell (1) + 12, 340, kw - 24, 14));
    filterC.box.setBounds (R (cell (1) + 12, 376, kw - 24, 28));
    fitLabel (noiseC.label);
    fitLabel (filterC.label);

    int k = 2;
    for (auto* kn : { &res, &width, &dj, &level })
    {
        kn->label.setBounds (R (cell (k), 340, kw, 14));
        fitLabel (kn->label);
        kn->label.setJustificationType (Justification::centred);
        kn->slider.setBounds (R (cell (k), 354, kw, 90));
        kn->slider.setTextBoxStyle (Slider::TextBoxBelow, false, roundToInt (kw * scale), roundToInt (18.0f * scale));
        if (kn == &dj)
        {
            // LOW / HI neben dem unteren Knob-Rand
            const float lw = 36.0f, cx = cell (k) + kw * 0.5f;
            colourLow.setBounds (R (cx - 40.0f - lw, 354 + 50, lw, 14));
            colourHigh.setBounds (R (cx + 40.0f, 354 + 50, lw, 14));
            fitLabel (colourLow);
            fitLabel (colourHigh);
        }
        ++k;
    }
}
