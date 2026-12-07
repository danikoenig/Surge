#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Colours.h"

namespace
{
const juce::StringArray sweepLengthNames { "1/4 bar", "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars" };
constexpr double sweepLengthBars[] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 };

juce::NormalisableRange<float> logRange (float lo, float hi)
{
    return { lo, hi,
             [] (float s, float e, float v) { return s * std::pow (e / s, v); },
             [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
             [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
}

int choiceIndex (const std::atomic<float>* p, int maxIndex)
{
    return juce::jlimit (0, maxIndex, (int) std::lround (p->load()));
}
} // namespace

const char* SurgeProcessor::prefixFor (int side)
{
    return side == sideRise ? "r_" : "f_";
}

juce::AudioProcessorValueTreeState::ParameterLayout SurgeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto addChoice = [&layout] (const String& id, const String& name, const StringArray& names, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, names, def));
    };
    auto addFloat = [&layout] (const String& id, const String& name, NormalisableRange<float> range, float def)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def));
    };

    addChoice ("noise", "Noise", StringArray { "White", "Pink", "Brown" }, 0);
    addChoice ("filter", "Filter", StringArray { "Lowpass", "Bandpass", "Highpass" }, 0);
    addFloat ("res", "Resonance", NormalisableRange<float> (0.0f, 1.0f), 0.3f);
    addFloat ("width", "Width", NormalisableRange<float> (0.0f, 1.0f), 1.0f);
    addFloat ("dj", "DJ Filter", NormalisableRange<float> (-1.0f, 1.0f), 0.0f);
    addFloat ("level", "Level", NormalisableRange<float> (-24.0f, 0.0f, 0.1f), -1.0f);
    addChoice ("theme", "Theme", SurgeColours::themeNames(), 0);

    // Rise
    addFloat ("r_start", "Rise Start", logRange (20.0f, 20000.0f), 200.0f);
    addFloat ("r_end", "Rise End", logRange (20.0f, 20000.0f), 12000.0f);
    addFloat ("r_curve", "Rise Curve", NormalisableRange<float> (-1.0f, 1.0f), 0.0f);
    addChoice ("r_length", "Rise Length", sweepLengthNames, 3);

    // Fall
    addFloat ("f_start", "Fall Start", logRange (20.0f, 20000.0f), 12000.0f);
    addFloat ("f_end", "Fall End", logRange (20.0f, 20000.0f), 200.0f);
    addFloat ("f_curve", "Fall Curve", NormalisableRange<float> (-1.0f, 1.0f), 0.0f);
    addChoice ("f_length", "Fall Length", sweepLengthNames, 3);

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

surge::SweepSettings SurgeProcessor::buildSettings (int side) const
{
    auto get = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    const juce::String pf = prefixFor (side);

    surge::SweepSettings s;
    s.kind = side == sideRise ? surge::Kind::rise : surge::Kind::fall;
    s.sampleRate = sampleRate.load();
    s.bpm = hostBpm.load();
    s.noise = (surge::NoiseType) choiceIndex (apvts.getRawParameterValue ("noise"), 2);
    s.filter = (surge::FilterType) choiceIndex (apvts.getRawParameterValue ("filter"), 2);
    s.resonance = get ("res");
    s.width = get ("width");
    s.djFilter = get ("dj");
    s.levelDb = get ("level");
    s.cutStartHz = get (pf + "start");
    s.cutEndHz = get (pf + "end");
    s.curve = get (pf + "curve");
    s.beats = sweepLengthBars[choiceIndex (apvts.getRawParameterValue (pf + "length"), 5)] * beatsPerBar.load();
    return s;
}

// Hintergrund-Thread: rendert alle Sweeps neu, sobald sich Parameter, Tempo oder Samplerate aendern.
void SurgeProcessor::run()
{
    while (! threadShouldExit())
    {
        if (sampleRate.load() > 0.0)
        {
            for (int side = 0; side < numSides; ++side)
            {
                if (threadShouldExit())
                    return;

                const auto s = buildSettings (side);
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
    if (side < 0 || side >= numSides)
        return;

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

    // Trigger aus MIDI: Noten unter C3 (60) = Rise, ab C3 = Fall
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            const int n = m.getNoteNumber();
            startPlayback (n < 60 ? sideRise : sideFall);
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            playSide = -1;
    }

    const int pending = pendingTrigger.exchange (-1);
    if (pending >= 0)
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
        for (size_t i = 0; i < progress.size(); ++i)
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

juce::String SurgeProcessor::describe (int side) const
{
    const auto len = sweepLengthNames[choiceIndex (apvts.getRawParameterValue (juce::String (prefixFor (side)) + "length"), 5)];
    return len + juce::String::fromUTF8 (" \xc2\xb7 ") + juce::String (hostBpm.load(), 1) + " bpm";
}

juce::File SurgeProcessor::exportSweep (int side)
{
    if (side < 0 || side >= numSides)
        return {};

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

    const juce::String kindName = side == sideRise ? "Rise" : "Fall";
    const juce::String lenName = describe (side).upToFirstOccurrenceOf (juce::String::fromUTF8 (" \xc2\xb7"), false, false).replace ("/", "-");
    const juce::String name = juce::String ("Surge ") + kindName + " " + lenName + " " + juce::String (juce::roundToInt (s.bpm)) + "bpm "
                            + juce::String (++exportCounter).paddedLeft ('0', 3);
    auto file = dir.getNonexistentChildFile (name, ".wav");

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
