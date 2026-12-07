#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Colours.h"

namespace
{
const juce::StringArray sweepLengthNames { "1/4 bar", "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars" };
constexpr double sweepLengthBars[] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 };
const juce::StringArray impactLengthNames { "1 beat", "2 beats", "1 bar", "2 bars", "4 bars" };
const juce::StringArray tailNames { "Off", "1/2 beat", "1 beat", "2 beats", "4 beats" };
constexpr double tailBeatValues[] = { 0.0, 0.5, 1.0, 2.0, 4.0 };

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
    return side == sideRise ? "r_" : side == sideFall ? "f_" : "i_";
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
    addFloat ("reverb", "Reverb", NormalisableRange<float> (0.0f, 1.0f), 0.0f);
    addFloat ("level", "Level", NormalisableRange<float> (-24.0f, 0.0f, 0.1f), -1.0f);
    addChoice ("theme", "Theme", SurgeColours::themeNames(), 0);

    // Rise
    addFloat ("r_start", "Rise Start", logRange (20.0f, 20000.0f), 200.0f);
    addFloat ("r_end", "Rise End", logRange (20.0f, 20000.0f), 12000.0f);
    addFloat ("r_curve", "Rise Curve", NormalisableRange<float> (-1.0f, 1.0f), 0.0f);
    addChoice ("r_length", "Rise Length", sweepLengthNames, 3);
    addChoice ("r_tail", "Rise Tail", tailNames, 0);

    // Fall
    addFloat ("f_start", "Fall Start", logRange (20.0f, 20000.0f), 12000.0f);
    addFloat ("f_end", "Fall End", logRange (20.0f, 20000.0f), 200.0f);
    addFloat ("f_curve", "Fall Curve", NormalisableRange<float> (-1.0f, 1.0f), 0.0f);
    addChoice ("f_length", "Fall Length", sweepLengthNames, 3);
    addChoice ("f_tail", "Fall Tail", tailNames, 2);

    // Impact: start/end sind Tonhoehen in Hz
    addChoice ("i_type", "Impact Type", StringArray { "Boom", "Hit", "Crash" }, 0);
    addChoice ("i_reverse", "Impact Direction", StringArray { "Normal", "Reverse" }, 0);
    addFloat ("i_start", "Impact Pitch Start", logRange (20.0f, 500.0f), 120.0f);
    addFloat ("i_end", "Impact Pitch End", logRange (20.0f, 500.0f), 40.0f);
    addFloat ("i_curve", "Impact Glide", NormalisableRange<float> (-1.0f, 1.0f), 0.0f);
    addChoice ("i_length", "Impact Length", impactLengthNames, 2);
    addChoice ("i_tail", "Impact Tail", tailNames, 3);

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
    s.kind = side == sideRise ? surge::Kind::rise : side == sideFall ? surge::Kind::fall : surge::Kind::impact;
    s.sampleRate = sampleRate.load();
    s.bpm = hostBpm.load();
    s.noise = (surge::NoiseType) choiceIndex (apvts.getRawParameterValue ("noise"), 2);
    s.filter = (surge::FilterType) choiceIndex (apvts.getRawParameterValue ("filter"), 2);
    s.resonance = get ("res");
    s.width = get ("width");
    s.reverbMix = get ("reverb");
    s.levelDb = get ("level");
    s.cutStartHz = get (pf + "start");
    s.cutEndHz = get (pf + "end");
    s.curve = get (pf + "curve");
    s.tailBeats = tailBeatValues[choiceIndex (apvts.getRawParameterValue (pf + "tail"), 4)];

    const double bar = beatsPerBar.load();
    if (side == sideImpact)
    {
        const double beatsByIndex[] = { 1.0, 2.0, bar, 2.0 * bar, 4.0 * bar };
        s.beats = beatsByIndex[choiceIndex (apvts.getRawParameterValue ("i_length"), 4)];
        s.impactType = (surge::ImpactType) choiceIndex (apvts.getRawParameterValue ("i_type"), 2);
        s.reverse = choiceIndex (apvts.getRawParameterValue ("i_reverse"), 1) == 1;
    }
    else
    {
        s.beats = sweepLengthBars[choiceIndex (apvts.getRawParameterValue (pf + "length"), 5)] * bar;
    }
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

    // Trigger aus MIDI: unter C3 (60) = Rise, C3 bis B3 = Fall, ab C4 (72) = Impact
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            const int n = m.getNoteNumber();
            startPlayback (n < 60 ? sideRise : n < 72 ? sideFall : sideImpact);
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
    const juce::String pf = prefixFor (side);
    juce::String len;
    if (side == sideImpact)
        len = impactLengthNames[choiceIndex (apvts.getRawParameterValue ("i_length"), 4)];
    else
        len = sweepLengthNames[choiceIndex (apvts.getRawParameterValue (pf + "length"), 5)];
    juce::String out = len + juce::String::fromUTF8 (" \xc2\xb7 ") + juce::String (hostBpm.load(), 1) + " bpm";
    if (choiceIndex (apvts.getRawParameterValue (pf + "tail"), 4) > 0)
        out += " + tail";
    return out;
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

    juce::String kindName = "Rise";
    if (side == sideFall)
        kindName = "Fall";
    else if (side == sideImpact)
    {
        static const char* typeNames[] = { "Boom", "Hit", "Crash" };
        kindName = juce::String ("Impact ") + typeNames[juce::jlimit (0, 2, (int) s.impactType)] + (s.reverse ? " Reverse" : "");
    }

    juce::String lenName = describe (side).upToFirstOccurrenceOf (juce::String::fromUTF8 (" \xc2\xb7"), false, false).replace ("/", "-");
    juce::String name = juce::String ("Surge ") + kindName + " " + lenName + " " + juce::String (juce::roundToInt (s.bpm)) + "bpm "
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
