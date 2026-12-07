#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Colours.h"

namespace
{
const juce::StringArray lengthNames { "1/4 bar", "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars" };
constexpr double lengthBars[] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 };

juce::NormalisableRange<float> cutoffRange()
{
    return { 20.0f, 20000.0f,
             [] (float s, float e, float v) { return s * std::pow (e / s, v); },
             [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
             [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout SurgeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "length", 1 }, "Length", lengthNames, 3));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "noise", 1 }, "Noise",
                                                        StringArray { "White", "Pink", "Brown" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "filter", 1 }, "Filter",
                                                        StringArray { "Lowpass", "Bandpass", "Highpass" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "res", 1 }, "Resonance",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.3f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "width", 1 }, "Width",
                                                       NormalisableRange<float> (0.0f, 1.0f), 1.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "reverb", 1 }, "Reverb",
                                                       NormalisableRange<float> (0.0f, 1.0f), 0.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "level", 1 }, "Level",
                                                       NormalisableRange<float> (-24.0f, 0.0f, 0.1f), -1.0f));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "theme", 1 }, "Theme",
                                                        SurgeColours::themeNames(), 0));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "r_start", 1 }, "Rise Start", cutoffRange(), 200.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "r_end", 1 }, "Rise End", cutoffRange(), 12000.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "r_curve", 1 }, "Rise Curve",
                                                       NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "f_start", 1 }, "Fall Start", cutoffRange(), 12000.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "f_end", 1 }, "Fall End", cutoffRange(), 200.0f));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "f_curve", 1 }, "Fall Curve",
                                                       NormalisableRange<float> (-1.0f, 1.0f), 0.0f));
    return layout;
}

SurgeProcessor::SurgeProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("Surge render"),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (auto& p : progress)
        p.store (-1.0f);
    startThread();
}

SurgeProcessor::~SurgeProcessor()
{
    stopThread (2000);
}

bool SurgeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void SurgeProcessor::prepareToPlay (double sr, int)
{
    sampleRate.store (sr);
    playBuffer.reset();
    playSide = -1;
    for (auto& p : progress)
        p.store (-1.0f);
}

surge::SweepSettings SurgeProcessor::buildSettings (bool rise) const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    surge::SweepSettings s;
    s.rise = rise;
    s.sampleRate = sampleRate.load();
    s.bpm = hostBpm.load();
    const int li = juce::jlimit (0, 5, (int) std::lround (get ("length")));
    s.beats = lengthBars[li] * beatsPerBar.load();
    s.noise = (surge::NoiseType) juce::jlimit (0, 2, (int) std::lround (get ("noise")));
    s.filter = (surge::FilterType) juce::jlimit (0, 2, (int) std::lround (get ("filter")));
    s.resonance = get ("res");
    s.width = get ("width");
    s.reverbMix = get ("reverb");
    s.levelDb = get ("level");
    s.cutStartHz = get (rise ? "r_start" : "f_start");
    s.cutEndHz = get (rise ? "r_end" : "f_end");
    s.curve = get (rise ? "r_curve" : "f_curve");
    return s;
}

// Hintergrund-Thread: rendert die beiden Sweeps neu, sobald sich Parameter, Tempo oder Samplerate aendern.
void SurgeProcessor::run()
{
    while (! threadShouldExit())
    {
        if (sampleRate.load() > 0.0)
        {
            for (int side = 0; side < 2; ++side)
            {
                if (threadShouldExit())
                    return;

                const auto s = buildSettings (side == sideRise);
                if (hasRendered[(size_t) side] && s == lastRendered[(size_t) side])
                    continue;

                auto buf = std::make_shared<const juce::AudioBuffer<float>> (surge::render (s));
                std::shared_ptr<const juce::AudioBuffer<float>> old;
                {
                    const juce::SpinLock::ScopedLockType sl (slots[(size_t) side].lock);
                    old = std::move (slots[(size_t) side].buffer);
                    slots[(size_t) side].buffer = buf;
                    slots[(size_t) side].settings = s;
                }
                graveyard[graveIndex++ % graveyard.size()] = std::move (old);
                lastRendered[(size_t) side] = s;
                hasRendered[(size_t) side] = true;
            }
        }
        wait (25);
    }
}

void SurgeProcessor::startPlayback (int side)
{
    std::shared_ptr<const juce::AudioBuffer<float>> b;
    {
        const juce::SpinLock::ScopedTryLockType sl (slots[(size_t) side].lock);
        if (! sl.isLocked())
            return;
        b = slots[(size_t) side].buffer;
    }
    if (b == nullptr)
        return;
    playBuffer = std::move (b);
    playPos = 0;
    playSide = side;
}

void SurgeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm())
                if (*bpm > 1.0)
                    hostBpm.store (*bpm);
            if (auto ts = pos->getTimeSignature())
                if (ts->denominator > 0 && ts->numerator > 0)
                    beatsPerBar.store ((double) ts->numerator * 4.0 / (double) ts->denominator);
        }
    }

    const int numSamples = buffer.getNumSamples();

    // Trigger aus MIDI: Noten unter C3 (60) = Riser, ab C3 = Downlifter. Sample-genau waere moeglich,
    // fuer Vorhoeren reicht der Blockanfang.
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
            startPlayback (m.getNoteNumber() < 60 ? sideRise : sideFall);
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            playSide = -1;
    }

    const int pending = pendingTrigger.exchange (-1);
    if (pending == sideRise || pending == sideFall)
        startPlayback (pending);

    if (playSide >= 0 && playBuffer != nullptr)
    {
        const int total = playBuffer->getNumSamples();
        const int n = juce::jmin (numSamples, total - playPos);
        if (n > 0)
        {
            for (int ch = 0; ch < juce::jmin (2, buffer.getNumChannels()); ++ch)
                buffer.copyFrom (ch, 0, *playBuffer, ch, playPos, n);
            playPos += n;
        }
        for (size_t i = 0; i < 2; ++i)
            progress[i].store ((int) i == playSide ? (float) playPos / (float) total : -1.0f);

        if (playPos >= total)
        {
            playSide = -1;
            playBuffer.reset(); // letzte Referenz liegt im Graveyard, hier wird nichts freigegeben
            for (auto& p : progress)
                p.store (-1.0f);
        }
    }
    else
    {
        for (auto& p : progress)
            p.store (-1.0f);
    }
}

juce::String SurgeProcessor::describe() const
{
    const int li = juce::jlimit (0, 5, (int) std::lround (apvts.getRawParameterValue ("length")->load()));
    return lengthNames[li] + juce::String::fromUTF8 (" \xc2\xb7 ") + juce::String (hostBpm.load(), 1) + " bpm";
}

juce::File SurgeProcessor::exportSweep (int side)
{
    std::shared_ptr<const juce::AudioBuffer<float>> b;
    surge::SweepSettings s;
    {
        const juce::SpinLock::ScopedLockType sl (slots[(size_t) side].lock);
        b = slots[(size_t) side].buffer;
        s = slots[(size_t) side].settings;
    }
    if (b == nullptr)
        return {};

    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Surge");
    if (! dir.createDirectory().wasOk())
        return {};

    const int li = juce::jlimit (0, 5, (int) std::lround (apvts.getRawParameterValue ("length")->load()));
    juce::String name = juce::String ("Surge ") + (s.rise ? "Rise " : "Fall ")
                      + lengthNames[li].replace ("/", "-") + " " + juce::String (juce::roundToInt (s.bpm)) + "bpm "
                      + juce::String (++exportCounter).paddedLeft ('0', 3) + ".wav";
    auto file = dir.getNonexistentChildFile (name.upToLastOccurrenceOf (".wav", false, false), ".wav");

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());
    if (stream == nullptr)
        return {};

    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (stream.get(), s.sampleRate, 2, 24, {}, 0));
    if (writer == nullptr)
        return {};
    stream.release(); // Writer besitzt den Stream
    writer->writeFromAudioSampleBuffer (*b, 0, b->getNumSamples());
    writer.reset();   // schliesst und schreibt den Header
    return file;
}

void SurgeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void SurgeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* SurgeProcessor::createEditor()
{
    return new SurgeEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SurgeProcessor();
}
