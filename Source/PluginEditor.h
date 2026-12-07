#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Look.h"

// Feld mit Filterverlauf (Cutoff ueber die Laenge) und Lautstaerkeverlauf.
// Die zwei Punkte links und rechts lassen sich senkrecht ziehen.
class SweepField : public juce::Component,
                   private juce::Timer
{
public:
    SweepField (SurgeProcessor& p, int sideIndex);
    void setTheme (const SurgeColours::Theme* t) { th = t; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }
    float scale() const noexcept { return (float) getWidth() / 376.0f; }
    juce::Rectangle<float> plotArea() const;
    float hzToY (float hz) const;
    float yToHz (float y) const;
    float readParam (const juce::String& id) const;
    void writeParam (const juce::String& id, float value);

    SurgeProcessor& proc;
    const int side;
    const SurgeColours::Theme* th = &SurgeColours::themeFor (0);
    juce::String prefix;
    juce::String activeId;
};

// Ziehbare Flaeche: beim Ziehen wird der aktuelle Sweep als WAV exportiert und an den Host uebergeben.
class DragExportButton : public juce::Component,
                         private juce::Timer
{
public:
    DragExportButton (SurgeProcessor& p, int sideIndex);
    void setTheme (const SurgeColours::Theme* t) { th = t; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { dragging = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    void timerCallback() override { repaint(); }

    SurgeProcessor& proc;
    const int side;
    const SurgeColours::Theme* th = &SurgeColours::themeFor (0);
    bool dragging = false;
};

class SurgeEditor : public juce::AudioProcessorEditor,
                    private juce::Timer
{
public:
    explicit SurgeEditor (SurgeProcessor&);
    ~SurgeEditor() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct Combo
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    void timerCallback() override;
    void addKnob (Knob& k, const juce::String& paramId, const juce::String& text, bool bipolar);
    void addCurve (Knob& k, const juce::String& paramId, const juce::String& text);
    void addCombo (Combo& c, const juce::String& paramId, const juce::String& text);
    void applyTheme (int index);
    void showThemeMenu();
    juce::Rectangle<int> R (float x, float y, float w, float h) const;

    static constexpr float designW = 800.0f, designH = 450.0f;   // 16:9
    float frameWidth() const noexcept { return 4.0f * scale; }

    SurgeProcessor& proc;
    SurgeLookAndFeel lnf;
    int themeIndex = 0;
    const SurgeColours::Theme* th = &SurgeColours::themeFor (0);
    float scale = 1.0f;

    SweepField riseField, fallField;
    DragExportButton riseDrag, fallDrag;
    juce::TextButton risePlay { "PLAY RISE" }, fallPlay { "PLAY FALL" };

    Combo lengthC[2], noiseC, filterC;
    Knob curveK[2];
    Knob res, width, dj, level;
    juce::Label colourLow, colourHigh;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SurgeEditor)
};
