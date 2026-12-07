#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Colours.h"

// Schrift je Theme (Init und Colorblind: Standardschrift von JUCE, wie bei den anderen Plugins)
inline juce::FontOptions surgeFont (const SurgeColours::Theme& t, float size, bool bold = false)
{
    juce::FontOptions f (size, bold ? juce::Font::bold : juce::Font::plain);
    if (t.fontName[0] != 0) f = f.withName (t.fontName);
    return f;
}

// Akzentfarben: Rise = blue, Fall = yellow, Impact = red (side: 0 Rise, 1 Fall, 2 Impact)
inline juce::Colour surgeAccent (const SurgeColours::Theme& t, int side)
{
    return side == 0 ? t.blue : side == 1 ? t.yellow : t.red;
}

// Look & Feel im Dani-Koenig-Design (wie Gain, Knack, One Shooter ...)
class SurgeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SurgeLookAndFeel();
    void setTheme (const SurgeColours::Theme* t);
    const SurgeColours::Theme& getTheme() const { return *theme; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

private:
    const SurgeColours::Theme* theme = &SurgeColours::themeFor (0);
};
