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
    juce::AudioProcessorValueTreeState apvts;

    // Vorhoeren aus der Oberflaeche (side: sideRise / sideFall)
    void triggerPreview (int side) { pendingTrigger.store (side); }
    // 0..1 waehrend der Wiedergabe, sonst -1
    float getProgress (int side) const { return progress[(size_t) side].load(); }

    // Schreibt den zuletzt gerenderten Sweep als 24-bit-WAV in ~/Music/Surge und liefert die Datei.
    juce::File exportSweep (int side);
    // Kurzbeschreibung fuer die Oberflaeche, z. B. "2 bars · 120 bpm"
    juce::String describe() const;

private:
    surge::SweepSettings buildSettings (bool rise) const;
    void run() override;
    void startPlayback (int side);

    struct Slot
    {
        juce::SpinLock lock;
        std::shared_ptr<const juce::AudioBuffer<float>> buffer;
        surge::SweepSettings settings;
    };
    std::array<Slot, 2> slots;
    std::array<std::shared_ptr<const juce::AudioBuffer<float>>, 32> graveyard;
    size_t graveIndex = 0;
    std::array<surge::SweepSettings, 2> lastRendered;
    std::array<bool, 2> hasRendered { false, false };

    std::atomic<double> sampleRate { 0.0 };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<double> beatsPerBar { 4.0 };
    std::atomic<int> pendingTrigger { -1 };
    std::array<std::atomic<float>, 2> progress;

    // nur Audio-Thread
    std::shared_ptr<const juce::AudioBuffer<float>> playBuffer;
    int playPos = 0;
    int playSide = -1;

    int exportCounter = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SurgeProcessor)
};
