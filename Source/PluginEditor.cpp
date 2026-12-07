#include "PluginEditor.h"

using namespace juce;
using namespace SurgeColours;

namespace
{
const String dot = String::fromUTF8 ("\xc2\xb7");
const char* sideNames[] = { "RISE", "FALL", "IMPACT" };

int choiceOf (SurgeProcessor& p, const char* id)
{
    return roundToInt (p.apvts.getRawParameterValue (id)->load());
}
} // namespace

//==============================================================================
SweepField::SweepField (SurgeProcessor& p, int sideIndex)
    : proc (p), side (sideIndex), prefix (SurgeProcessor::prefixFor (sideIndex))
{
    if (isImpact())
    {
        loHz = 20.0f;
        hiHz = 500.0f;
    }
    startTimerHz (30);
}

bool SweepField::impactReversed() const { return isImpact() && choiceOf (proc, "i_reverse") == 1; }
bool SweepField::impactIsCrash() const { return isImpact() && choiceOf (proc, "i_type") == 2; }

// Beim Reverse-Impact ist die Anzeige gespiegelt: links liegt das Ende des Pitch-Drops.
String SweepField::idForLeft() const  { return prefix + (impactReversed() ? "end" : "start"); }
String SweepField::idForRight() const { return prefix + (impactReversed() ? "start" : "end"); }

Rectangle<float> SweepField::plotArea() const
{
    const float s = scale();
    return getLocalBounds().toFloat().reduced (18.0f * s, 28.0f * s).withTrimmedBottom (2.0f * s);
}

float SweepField::hzToY (float hz) const
{
    const auto r = plotArea();
    const float pos = std::log (jlimit (loHz, hiHz, hz) / loHz) / std::log (hiHz / loHz);
    return r.getBottom() - pos * r.getHeight();
}

float SweepField::yToHz (float y) const
{
    const auto r = plotArea();
    const float pos = jlimit (0.0f, 1.0f, (r.getBottom() - y) / r.getHeight());
    return loHz * std::pow (hiHz / loHz, pos);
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
    const Colour accent = surgeAccent (*th, side);

    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (card);
    g.fillRoundedRectangle (bounds, th->radius + 3.0f);
    g.setColour (cardBorder);
    g.drawRoundedRectangle (bounds, th->radius + 3.0f, 1.2f);

    const auto r = plotArea();
    const bool crash = impactIsCrash();

    // Raster
    g.setFont (surgeFont (*th, 9.5f * s));
    const std::vector<float> lines = isImpact() ? std::vector<float> { 40.0f, 80.0f, 160.0f, 320.0f }
                                                : std::vector<float> { 100.0f, 1000.0f, 10000.0f };
    for (float hz : lines)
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

    const float curve = readParam (prefix + "curve");
    const int steps = 120;

    // Lautstaerkeverlauf als Flaeche, Cutoff- bzw. Pitch-Verlauf als Linie
    Path gainPath, linePath;
    gainPath.startNewSubPath (r.getX(), r.getBottom());

    if (! isImpact())
    {
        const float startHz = readParam (prefix + "start");
        const float endHz = readParam (prefix + "end");
        const float p = std::pow (4.0f, curve);
        const bool rise = side == SurgeProcessor::sideRise;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = (float) i / (float) steps;
            const float u = std::pow (t, p);
            const float x = r.getX() + t * r.getWidth();
            gainPath.lineTo (x, r.getBottom() - (rise ? u : 1.0f - u) * r.getHeight());
            const float hz = startHz * std::pow (endHz / startHz, u);
            if (i == 0) linePath.startNewSubPath (x, hzToY (hz));
            else        linePath.lineTo (x, hzToY (hz));
        }
    }
    else
    {
        // schematisch: Pitch-Drop und Decay (Reverse gespiegelt)
        static const float rates[] = { 5.0f, 10.0f, 4.0f };
        const float rate = rates[jlimit (0, 2, choiceOf (proc, "i_type"))];
        const float k = 10.0f * std::pow (4.0f, -curve);
        const float startHz = readParam ("i_start"), endHz = readParam ("i_end");
        const bool rev = impactReversed();
        for (int i = 0; i <= steps; ++i)
        {
            const float t = (float) i / (float) steps;
            const float td = rev ? 1.0f - t : t;
            const float x = r.getX() + t * r.getWidth();
            gainPath.lineTo (x, r.getBottom() - std::exp (-rate * td) * r.getHeight());
            const float hz = endHz + (startHz - endHz) * std::exp (-td * k);
            if (i == 0) linePath.startNewSubPath (x, hzToY (hz));
            else        linePath.lineTo (x, hzToY (hz));
        }
    }
    gainPath.lineTo (r.getRight(), r.getBottom());
    gainPath.closeSubPath();
    g.setColour (accent.withAlpha (0.12f));
    g.fillPath (gainPath);

    if (! crash)
    {
        g.setColour (accent.withAlpha (0.25f));
        g.strokePath (linePath, PathStrokeType (6.0f * s));
        g.setColour (accent);
        g.strokePath (linePath, PathStrokeType (2.4f * s));

        const float hr = 7.0f * s;
        const String left = idForLeft(), right = idForRight();
        for (auto pt : { Point<float> (r.getX(), hzToY (readParam (left))), Point<float> (r.getRight(), hzToY (readParam (right))) })
        {
            g.setColour (inset);
            g.fillEllipse (pt.x - hr, pt.y - hr, hr * 2.0f, hr * 2.0f);
            g.setColour (accent);
            g.drawEllipse (pt.x - hr, pt.y - hr, hr * 2.0f, hr * 2.0f, 2.0f);
        }
    }
    else
    {
        g.setColour (textDim);
        g.setFont (surgeFont (*th, 10.0f * s));
        g.drawText ("Crash is noise, no pitch", r.withTrimmedTop (r.getHeight() * 0.35f).withHeight (16.0f * s),
                    Justification::centred, false);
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
    if (impactIsCrash())
        return;
    activeId = e.position.x < plotArea().getCentreX() ? idForLeft() : idForRight();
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
    if (impactIsCrash())
        return;
    const String id = e.position.x < plotArea().getCentreX() ? idForLeft() : idForRight();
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
      impactField (p, SurgeProcessor::sideImpact),
      riseDrag (p, SurgeProcessor::sideRise), fallDrag (p, SurgeProcessor::sideFall),
      impactDrag (p, SurgeProcessor::sideImpact)
{
    themeIndex = roundToInt (proc.apvts.getRawParameterValue ("theme")->load());
    th = &themeFor (themeIndex);
    lnf.setTheme (th);
    setLookAndFeel (&lnf);

    for (auto* c : std::initializer_list<Component*> { &riseField, &fallField, &impactField, &riseDrag, &fallDrag,
                                                       &impactDrag, &risePlay, &fallPlay, &impactPlay, &reverseBtn })
        addAndMakeVisible (*c);

    risePlay.onClick = [this] { proc.triggerPreview (SurgeProcessor::sideRise); };
    fallPlay.onClick = [this] { proc.triggerPreview (SurgeProcessor::sideFall); };
    impactPlay.onClick = [this] { proc.triggerPreview (SurgeProcessor::sideImpact); };
    risePlay.setTooltip ("Play the rise (or any MIDI key below C3)");
    fallPlay.setTooltip ("Play the fall (MIDI keys C3 to B3)");
    impactPlay.setTooltip ("Play the impact (MIDI keys from C4 up)");

    reverseBtn.setClickingTogglesState (true);
    reverseBtn.setTooltip ("Play the impact backwards, it ends on the hit (the tail is not used)");
    reverseAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "i_reverse", reverseBtn);

    const char* ids[] = { "r_", "f_", "i_" };
    for (int i = 0; i < 3; ++i)
    {
        addCombo (lengthC[i], String (ids[i]) + "length", "LENGTH");
        addCombo (tailC[i], String (ids[i]) + "tail", "TAIL");
        addCurve (curveK[i], String (ids[i]) + "curve", i == 2 ? "GLIDE" : "CURVE");
    }
    addCombo (typeC, "i_type", "TYPE");
    addCombo (noiseC, "noise", "NOISE");
    addCombo (filterC, "filter", "FILTER");
    addKnob (res, "res", "RESONANCE");
    addKnob (width, "width", "WIDTH");
    addKnob (reverb, "reverb", "REVERB");
    addKnob (level, "level", "LEVEL");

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

void SurgeEditor::addKnob (Knob& k, const String& paramId, const String& text)
{
    k.slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 70, 16);
    k.slider.setRotaryParameters (-0.75f * MathConstants<float>::pi, 0.75f * MathConstants<float>::pi, true);
    k.slider.setMouseDragSensitivity (200);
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
    for (auto* f : { &riseField, &fallField, &impactField })
        f->setTheme (th);
    for (auto* d : { &riseDrag, &fallDrag, &impactDrag })
        d->setTheme (th);

    for (int i = 0; i < 3; ++i)
        curveK[i].slider.getProperties().set ("tint", surgeAccent (*th, i).toString());
    risePlay.getProperties().set ("tint", surgeAccent (*th, 0).toString());
    fallPlay.getProperties().set ("tint", surgeAccent (*th, 1).toString());
    impactPlay.getProperties().set ("tint", surgeAccent (*th, 2).toString());
    reverseBtn.getProperties().set ("tint", surgeAccent (*th, 2).toString());
    for (auto* k : { &res, &width, &reverb, &level })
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

    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (R (400, 10, 160, 48))).withMinimumWidth (180),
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
    g.drawHorizontalLine (roundToInt (300.0f * scale), 16.0f * scale, (designW - 16.0f) * scale);
    g.drawHorizontalLine (roundToInt (392.0f * scale), 16.0f * scale, (designW - 16.0f) * scale);
}

void SurgeEditor::resized()
{
    scale = (float) getWidth() / designW;

    const float gap = 16.0f, cw = (designW - 2.0f * 16.0f - 2.0f * gap) / 3.0f;
    SweepField* fields[] = { &riseField, &fallField, &impactField };
    DragExportButton* drags[] = { &riseDrag, &fallDrag, &impactDrag };
    TextButton* plays[] = { &risePlay, &fallPlay, &impactPlay };

    auto fitLabel = [this] (Label& l) { l.setFont (surgeFont (*th, 10.0f * scale, true)); l.setColour (Label::textColourId, th->textDim); };

    for (int i = 0; i < 3; ++i)
    {
        const float x0 = 16.0f + (float) i * (cw + gap);
        fields[i]->setBounds (R (x0, 76, cw, 172));
        plays[i]->setBounds (R (x0, 258, 100, 34));
        drags[i]->setBounds (R (x0 + 108, 258, cw - 108, 34));

        // Reihe 1: Combos mit Beschriftung darueber
        auto place = [&] (Combo& c, float x, float w)
        {
            c.label.setBounds (R (x, 306, w, 14));
            c.box.setBounds (R (x, 322, w, 26));
            fitLabel (c.label);
        };
        if (i < 2)
        {
            place (lengthC[i], x0, 142);
            place (tailC[i], x0 + (cw - 142), 142);
        }
        else
        {
            const float w = (cw - 2.0f * 12.0f) / 3.0f;
            place (typeC, x0, w);
            place (lengthC[i], x0 + w + 12.0f, w);
            place (tailC[i], x0 + 2.0f * (w + 12.0f), w);
        }

        // Reihe 2: Curve bzw. Glide (beim Impact daneben der Reverse-Schalter)
        float lx = x0;
        if (i == 2)
        {
            reverseBtn.setBounds (R (x0, 356, 96, 26));
            lx = x0 + 108.0f;
        }
        curveK[i].label.setBounds (R (lx, 356, 46, 26));
        fitLabel (curveK[i].label);
        curveK[i].slider.setBounds (R (lx + 48.0f, 356, x0 + cw - (lx + 48.0f), 26));
    }

    // Globale Reihe
    const float kw = (designW - 32.0f) / 6.0f;
    auto cell = [&] (int k) { return 16.0f + (float) k * kw; };
    noiseC.label.setBounds (R (cell (0) + 15, 398, 124, 14));
    noiseC.box.setBounds (R (cell (0) + 15, 440, 124, 28));
    filterC.label.setBounds (R (cell (1) + 15, 398, 124, 14));
    filterC.box.setBounds (R (cell (1) + 15, 440, 124, 28));
    fitLabel (noiseC.label);
    fitLabel (filterC.label);

    int k = 2;
    for (auto* kn : { &res, &width, &reverb, &level })
    {
        kn->label.setBounds (R (cell (k), 398, kw, 14));
        kn->label.setFont (surgeFont (*th, 10.0f * scale, true));
        kn->label.setColour (Label::textColourId, th->textDim);
        kn->slider.setBounds (R (cell (k), 412, kw, 116));
        kn->slider.setTextBoxStyle (Slider::TextBoxBelow, false, roundToInt (kw * scale), roundToInt (20.0f * scale));
        ++k;
    }
}
