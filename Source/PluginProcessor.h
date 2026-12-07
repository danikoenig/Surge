#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>
#include "SurgeEngine.h"

class SurgeProcessor : public juce::AudioProcessor,
                       private juce::Thread
{
public:
    static constexpr int sideRise = 0;
    static constexpr int sideFall = 1;
    static constexpr int sideImpact = 2;
    static constexpr int numSides = 3;

    SurgeProcessor();
    ~SurgeProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Surge"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const char* prefixFor (int side);   // "r_", "f_", "i_"
    juce::AudioProcessorValueTreeState apvts;

    // Vorhoeren aus der Oberflaeche (side: sideRise / sideFall / sideImpact)
    void triggerPreview (int side) { pendingTrigger.store (side); }
    // 0..1 waehrend der Wiedergabe, sonst -1
    float getProgress (int side) const { return progress[(size_t) side].load(); }

    // Schreibt den zuletzt gerenderten Sweep als 24-bit-WAV in ~/Music/Surge und liefert die Datei.
    juce::File exportSweep (int side);
    // Kurzbeschreibung fuer die Oberflaeche, z. B. "2 bars · 120 bpm"
    juce::String describe (int side) const;

private:
    surge::SweepSettings buildSettings (int side) const;
    void run() override;
    void startPlayback (int side);

    struct Slot
    {
        juce::SpinLock lock;
        std::shared_ptr<const juce::AudioBuffer<float>> buffer;
        surge::SweepSettings settings;
    };
    std::array<Slot, numSides> slots;
    std::array<std::shared_ptr<const juce::AudioBuffer<float>>, 48> graveyard;
    size_t graveIndex = 0;
    std::array<surge::SweepSettings, numSides> lastRendered;
    std::array<bool, numSides> hasRendered { false, false, false };

    std::atomic<double> sampleRate { 0.0 };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<double> beatsPerBar { 4.0 };
    std::atomic<int> pendingTrigger { -1 };
    std::array<std::atomic<float>, numSides> progress;

    // nur Audio-Thread
    std::shared_ptr<const juce::AudioBuffer<float>> playBuffer;
    int playPos = 0;
    int playSide = -1;

    int exportCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SurgeProcessor)
};
