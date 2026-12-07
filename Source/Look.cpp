#include "Look.h"

using namespace juce;
using namespace SurgeColours;

SurgeLookAndFeel::SurgeLookAndFeel()
{
    setTheme (theme);
}

void SurgeLookAndFeel::setTheme (const SurgeColours::Theme* t)
{
    theme = t;
    SURGE_LOCALS (*theme);
    setColour (Slider::textBoxTextColourId, text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, blue.withAlpha (0.4f));
    setColour (Label::textColourId, text);
    setColour (TextEditor::highlightColourId, blue.withAlpha (0.35f));
    setColour (CaretComponent::caretColourId, text);
    setColour (TooltipWindow::backgroundColourId, card);
    setColour (TooltipWindow::textColourId, text);
    setColour (ComboBox::backgroundColourId, inset);
    setColour (ComboBox::textColourId, text);
    setColour (ComboBox::outlineColourId, cardBorder);
    setColour (ComboBox::arrowColourId, textDim);
    setColour (PopupMenu::backgroundColourId, card);
    setColour (PopupMenu::textColourId, text);
    setColour (PopupMenu::highlightedBackgroundColourId, cardBorder);
    setColour (PopupMenu::highlightedTextColourId, text);
}

Label* SurgeLookAndFeel::createSliderTextBox (Slider& s)
{
    SURGE_LOCALS (*theme);
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (surgeFont (*theme, 13.0f, true));
    l->setJustificationType (Justification::centred);
    l->setColour (Label::textColourId, text);
    l->setColour (Label::backgroundColourId, Colours::transparentBlack);
    l->setColour (Label::outlineColourId, Colours::transparentBlack);
    l->setColour (TextEditor::backgroundColourId, inset);
    l->setColour (TextEditor::textColourId, text);
    l->setColour (TextEditor::outlineColourId, textDim);
    return l;
}

void SurgeLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, Slider& s)
{
    SURGE_LOCALS (*theme);
    const Colour col = Colour::fromString (s.getProperties().getWithDefault ("tint", blue.toString()).toString());
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const bool hover = s.isMouseOverOrDragging();
    const float glow = 0.2f * theme->glowScale + 0.1f;

    auto bounds = Rectangle<int> (x, y, w, h).toFloat();
    const float size = jmin (bounds.getWidth(), bounds.getHeight()) - 8.0f;
    auto r = Rectangle<float> (size, size).withCentre (bounds.getCentre());
    const auto c = r.getCentre();
    const float radius = size * 0.5f;
    const float lineW = jmax (3.0f, size * 0.07f);
    const float arcR = radius - lineW * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float zeroAngle = bipolar ? startAngle + 0.5f * (endAngle - startAngle) : startAngle;

    for (int i = 0; i < 4; ++i)
    {
        g.setColour (col.withAlpha ((0.04f + 0.5f * glow) * (0.22f - (float) i * 0.05f)));
        g.drawEllipse (r.expanded ((float) i * size * 0.012f + 1.0f), lineW * 0.7f);
    }

    Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (knobTrack);
    g.strokePath (track, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

    if (std::abs (angle - zeroAngle) > 0.01f)
    {
        Path val;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (zeroAngle, angle), jmax (zeroAngle, angle), true);
        g.setColour (col.withAlpha (0.25f));
        g.strokePath (val, PathStrokeType (lineW * 1.6f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (col);
        g.strokePath (val, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));
    }

    if (bipolar)
    {
        g.setColour (text.withAlpha (0.8f));
        g.drawLine (c.x, r.getY() - 2.0f, c.x, r.getY() + lineW + 1.0f, 1.6f);
    }

    const float bodyR = arcR - lineW * 1.6f;
    auto body = Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (c);
    g.setGradientFill (ColourGradient (knobBody.brighter (hover ? 0.3f : 0.18f), body.getX(), body.getY(),
                                       knobBody.darker (0.45f), body.getRight(), body.getBottom(), false));
    g.fillEllipse (body);
    g.setGradientFill (ColourGradient (col.withAlpha (0.0f), c.x, c.y,
                                       col.withAlpha (jmin (0.8f, 0.03f + 0.55f * glow)), c.x + bodyR, c.y, true));
    g.fillEllipse (body);
    g.setColour (text.withAlpha (theme->ticks ? 0.30f : 0.07f));
    g.drawEllipse (body.reduced (0.5f), theme->ticks ? 1.4f : 1.0f);

    const float px = c.x + std::sin (angle) * bodyR * 0.80f, py = c.y - std::cos (angle) * bodyR * 0.80f;
    const float qx = c.x + std::sin (angle) * bodyR * 0.30f, qy = c.y - std::cos (angle) * bodyR * 0.30f;
    g.setColour (col.withAlpha (0.4f));
    g.drawLine (qx, qy, px, py, 6.0f);
    g.setColour (text);
    g.drawLine (qx, qy, px, py, 2.8f);
}

void SurgeLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool down)
{
    SURGE_LOCALS (*theme);
    const float rad = theme->radius;
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const Colour col = Colour::fromString (b.getProperties().getWithDefault ("tint", blue.toString()).toString());
    const bool on = b.getToggleState();

    g.setColour (down ? btnHover.brighter (0.15f) : highlighted ? btnHover : btn);
    g.fillRoundedRectangle (r, rad);
    g.setColour (col.withAlpha (on ? 0.35f : down ? 0.25f : 0.10f));
    g.fillRoundedRectangle (r, rad);
    g.setColour (on ? col : cardBorder.brighter (0.15f));
    g.drawRoundedRectangle (r, rad, 1.2f);
}

void SurgeLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos,
                                         float, float, Slider::SliderStyle, Slider& s)
{
    SURGE_LOCALS (*theme);
    const Colour col = Colour::fromString (s.getProperties().getWithDefault ("tint", blue.toString()).toString());
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const float cy = (float) y + (float) h * 0.5f;
    const float x0 = (float) x + 6.0f, x1 = (float) (x + w) - 6.0f;
    const float lineW = jmax (3.0f, (float) h * 0.16f);
    const float zero = bipolar ? 0.5f * (x0 + x1) : x0;

    g.setColour (knobTrack);
    g.drawLine (x0, cy, x1, cy, lineW);
    g.setColour (col.withAlpha (0.25f));
    g.drawLine (zero, cy, pos, cy, lineW * 1.7f);
    g.setColour (col);
    g.drawLine (zero, cy, pos, cy, lineW);
    if (bipolar)
    {
        g.setColour (text.withAlpha (0.7f));
        g.drawLine (zero, cy - lineW * 1.3f, zero, cy + lineW * 1.3f, 1.4f);
    }

    const float tr = jmax (5.0f, (float) h * 0.28f);
    g.setColour (knobBody.brighter (s.isMouseOverOrDragging() ? 0.35f : 0.2f));
    g.fillEllipse (pos - tr, cy - tr, tr * 2.0f, tr * 2.0f);
    g.setColour (text);
    g.drawEllipse (pos - tr, cy - tr, tr * 2.0f, tr * 2.0f, 1.6f);
}

void SurgeLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    SURGE_LOCALS (*theme);
    const float s = (float) b.getHeight() / 36.0f;
    g.setColour (btnText.withAlpha (0.92f));
    g.setFont (surgeFont (*theme, 12.0f * s, true));
    g.drawText (b.getButtonText(), b.getLocalBounds().toFloat(), Justification::centred);
}

void SurgeLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    SURGE_LOCALS (*theme);
    auto r = Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.isMouseOver() ? btnHover : btn);
    g.fillRoundedRectangle (r, theme->radius);
    g.setColour (cardBorder.brighter (0.15f));
    g.drawRoundedRectangle (r, theme->radius, 1.2f);

    const float ah = (float) h * 0.14f;
    Path arrow;
    const float cx = (float) w - (float) h * 0.5f, cy = (float) h * 0.5f;
    arrow.addTriangle (cx - ah * 1.2f, cy - ah * 0.5f, cx + ah * 1.2f, cy - ah * 0.5f, cx, cy + ah * 0.8f);
    g.setColour (textDim);
    g.fillPath (arrow);
}

Font SurgeLookAndFeel::getComboBoxFont (ComboBox& box)
{
    return Font (surgeFont (*theme, jmax (10.0f, (float) box.getHeight() * 0.5f), true));
}

void SurgeLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (8, 1, box.getWidth() - box.getHeight() - 8, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}
