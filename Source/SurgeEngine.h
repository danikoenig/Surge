#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

namespace surge
{
enum class Kind { rise = 0, fall, impact };
enum class NoiseType { white = 0, pink, brown };
enum class FilterType { lowpass = 0, bandpass, highpass };
enum class ImpactType { boom = 0, hit, crash };

struct SweepSettings
{
    Kind kind = Kind::rise;
    double sampleRate = 48000.0;
    double bpm = 120.0;
    double beats = 4.0;         // Laenge in Beats (Viertel), ohne Tail
    double tailBeats = 0.0;     // Hall-Tail hinter dem Ende, wird an die Laenge angehaengt
    NoiseType noise = NoiseType::white;
    FilterType filter = FilterType::lowpass;
    float cutStartHz = 200.0f;  // Rise/Fall: Cutoff am Anfang, Impact: Tonhoehe am Anfang
    float cutEndHz = 12000.0f;  // Rise/Fall: Cutoff am Ende, Impact: Tonhoehe am Ende
    float resonance = 0.3f;     // 0..1
    float curve = 0.0f;         // -1..1 (Impact: Geschwindigkeit des Pitch-Drops)
    float width = 1.0f;         // 0..1
    float reverbMix = 0.0f;     // 0..1
    float levelDb = -1.0f;      // Spitzenpegel nach Normalisierung
    ImpactType impactType = ImpactType::boom;
    bool reverse = false;       // Impact rueckwaerts: endet auf dem Schlag
    int seed = 1;

    bool isRise() const noexcept { return kind == Kind::rise; }

    bool operator== (const SweepSettings& o) const noexcept
    {
        return kind == o.kind && sampleRate == o.sampleRate && bpm == o.bpm && beats == o.beats
            && tailBeats == o.tailBeats && noise == o.noise && filter == o.filter
            && cutStartHz == o.cutStartHz && cutEndHz == o.cutEndHz && resonance == o.resonance
            && curve == o.curve && width == o.width && reverbMix == o.reverbMix && levelDb == o.levelDb
            && impactType == o.impactType && reverse == o.reverse && seed == o.seed;
    }
    bool operator!= (const SweepSettings& o) const noexcept { return ! (*this == o); }
};

// Rauschquelle, pro Kanal eine Instanz, deterministisch ueber den Seed.
class NoiseSource
{
public:
    NoiseSource (NoiseType t, int seed) : type (t), rng ((juce::int64) seed) {}

    float next() noexcept
    {
        const float w = rng.nextFloat() * 2.0f - 1.0f;
        switch (type)
        {
            case NoiseType::white: return w;
            case NoiseType::pink:
            {
                // Paul Kellet, ungefaehr -3 dB/Okt
                b0 = 0.99886f * b0 + w * 0.0555179f;
                b1 = 0.99332f * b1 + w * 0.0750759f;
                b2 = 0.96900f * b2 + w * 0.1538520f;
                b3 = 0.86650f * b3 + w * 0.3104856f;
                b4 = 0.55000f * b4 + w * 0.5329522f;
                b5 = -0.7616f * b5 - w * 0.0168980f;
                const float p = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f;
                b6 = w * 0.115926f;
                return p * 0.11f;
            }
            case NoiseType::brown:
            {
                brown = (brown + 0.02f * w) / 1.02f;
                return brown * 3.5f;
            }
        }
        return w;
    }

private:
    NoiseType type;
    juce::Random rng;
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0, brown = 0;
};

// Zustandsvariablen-Filter (TPT), Ausgabe je nach Typ.
class Svf
{
public:
    void set (double sr, float fc, float resonance, FilterType t) noexcept
    {
        const float maxFc = (float) (0.45 * sr);
        fc = juce::jlimit (20.0f, juce::jmin (20000.0f, maxFc), fc);
        k = 1.41f - 1.33f * juce::jlimit (0.0f, 1.0f, resonance);
        const float g = std::tan (juce::MathConstants<float>::pi * fc / (float) sr);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
        type = t;
    }

    float process (float x) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        switch (type)
        {
            case FilterType::lowpass:  return v2;
            case FilterType::bandpass: return v1;
            case FilterType::highpass: return x - k * v1 - v2;
        }
        return v2;
    }

private:
    float a1 = 0, a2 = 0, a3 = 0, k = 1, ic1 = 0, ic2 = 0;
    FilterType type = FilterType::lowpass;
};

inline double beatsToSamples (double beats, double bpm, double sr) noexcept
{
    return beats * 60.0 / juce::jmax (1.0, bpm) * sr;
}

inline int mainSamples (const SweepSettings& s) noexcept
{
    return juce::jmax (64, (int) std::lround (beatsToSamples (s.beats, s.bpm, s.sampleRate)));
}

inline int tailSamples (const SweepSettings& s) noexcept
{
    return s.tailBeats > 0.0 ? (int) std::lround (beatsToSamples (s.tailBeats, s.bpm, s.sampleRate)) : 0;
}

namespace detail
{
inline void applyWidth (juce::AudioBuffer<float>& buf, float width)
{
    const float w = juce::jlimit (0.0f, 1.0f, width);
    auto* L = buf.getWritePointer (0);
    auto* R = buf.getWritePointer (1);
    for (int i = 0; i < buf.getNumSamples(); ++i)
    {
        const float m = 0.5f * (L[i] + R[i]);
        const float sd = 0.5f * (L[i] - R[i]) * w;
        L[i] = m + sd;
        R[i] = m - sd;
    }
}

inline void applyReverb (juce::AudioBuffer<float>& buf, double sr, float mix, int numSamples)
{
    if (mix <= 0.001f)
        return;
    juce::Reverb reverb;
    reverb.setSampleRate (sr);
    juce::Reverb::Parameters rp;
    rp.roomSize = 0.85f;
    rp.damping = 0.4f;
    rp.width = 1.0f;
    rp.freezeMode = 0.0f;
    rp.wetLevel = 0.5f * mix;
    rp.dryLevel = 1.0f - 0.5f * mix;
    reverb.setParameters (rp);
    reverb.processStereo (buf.getWritePointer (0), buf.getWritePointer (1), numSamples);
}

inline void fadeIn (juce::AudioBuffer<float>& buf, int len)
{
    len = juce::jmin (len, buf.getNumSamples());
    for (int i = 0; i < len; ++i)
        for (int c = 0; c < 2; ++c)
            buf.getWritePointer (c)[i] *= (float) i / (float) len;
}

inline void fadeOut (juce::AudioBuffer<float>& buf, int len)
{
    const int n = buf.getNumSamples();
    len = juce::jmin (len, n);
    for (int i = 0; i < len; ++i)
        for (int c = 0; c < 2; ++c)
            buf.getWritePointer (c)[n - 1 - i] *= (float) i / (float) len;
}

inline void normalise (juce::AudioBuffer<float>& buf, float levelDb)
{
    const float peak = buf.getMagnitude (0, buf.getNumSamples());
    if (peak > 1.0e-6f)
        buf.applyGain (juce::Decibels::decibelsToGain (juce::jmin (0.0f, levelDb)) / peak);
}

inline void reverseBuffer (juce::AudioBuffer<float>& buf, int numSamples)
{
    for (int c = 0; c < 2; ++c)
        std::reverse (buf.getWritePointer (c), buf.getWritePointer (c) + numSamples);
}
} // namespace detail

// Riser / Downlifter: Rauschen durch einen Filter-Sweep mit Lautstaerkeverlauf.
inline juce::AudioBuffer<float> renderSweep (const SweepSettings& s)
{
    const int n = mainSamples (s);
    const int tail = tailSamples (s);
    const int total = n + tail;
    juce::AudioBuffer<float> buf (2, total);
    buf.clear();

    NoiseSource noiseL (s.noise, s.seed * 2 + 1), noiseR (s.noise, s.seed * 2 + 2);
    Svf filtL, filtR;

    const bool rise = s.isRise();
    const float p = std::pow (4.0f, juce::jlimit (-1.0f, 1.0f, s.curve));
    const float startHz = juce::jlimit (20.0f, 20000.0f, s.cutStartHz);
    const float endHz = juce::jlimit (20.0f, 20000.0f, s.cutEndHz);
    const float ratio = endHz / startHz;
    constexpr int controlRate = 8;

    auto* L = buf.getWritePointer (0);
    auto* R = buf.getWritePointer (1);

    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i / (float) (n - 1);
        const float u = std::pow (t, p);

        if (i % controlRate == 0)
        {
            const float fc = startHz * std::pow (ratio, u);
            filtL.set (s.sampleRate, fc, s.resonance, s.filter);
            filtR.set (s.sampleRate, fc, s.resonance, s.filter);
        }

        const float gain = rise ? u : (1.0f - u);
        L[i] = filtL.process (noiseL.next()) * gain;
        R[i] = filtR.process (noiseR.next()) * gain;
    }

    detail::applyWidth (buf, s.width);
    // ein Tail braucht Hall: mindestens 20 Prozent, damit er hoerbar ist
    detail::applyReverb (buf, s.sampleRate, tail > 0 ? juce::jmax (s.reverbMix, 0.2f) : s.reverbMix, total);

    detail::fadeIn (buf, 32);
    // Der Riser endet bewusst hart auf der Zielposition. Downlifter und Tails blenden am Ende kurz aus.
    if (! rise || tail > 0)
        detail::fadeOut (buf, 64);

    detail::normalise (buf, s.levelDb);
    return buf;
}

// Impact: Boom (Sinus-Drop + Noise-Burst), Hit (kurzer Schlag), Crash (gefilterter Noise-Burst).
inline juce::AudioBuffer<float> renderImpact (const SweepSettings& s)
{
    const int n = mainSamples (s);
    const int tail = s.reverse ? 0 : tailSamples (s);
    const int total = n + tail;
    juce::AudioBuffer<float> buf (2, total);
    buf.clear();

    const double sr = s.sampleRate;
    const float tauGlide = 0.05f * std::pow (4.0f, juce::jlimit (-1.0f, 1.0f, s.curve));   // Sekunden
    const float startHz = juce::jlimit (20.0f, 500.0f, s.cutStartHz);
    const float endHz = juce::jlimit (20.0f, 500.0f, s.cutEndHz);

    float decayRate = 5.0f;
    switch (s.impactType)
    {
        case ImpactType::boom:  decayRate = 5.0f;  break;
        case ImpactType::hit:   decayRate = 10.0f; break;
        case ImpactType::crash: decayRate = 4.0f;  break;
    }

    NoiseSource burstL (NoiseType::white, s.seed * 2 + 11), burstR (NoiseType::white, s.seed * 2 + 12);
    NoiseSource crashL (s.noise, s.seed * 2 + 21), crashR (s.noise, s.seed * 2 + 22);
    Svf shapeL, shapeR;
    if (s.impactType == ImpactType::boom)
    {
        shapeL.set (sr, 3500.0f, 0.0f, FilterType::lowpass);
        shapeR.set (sr, 3500.0f, 0.0f, FilterType::lowpass);
    }
    else if (s.impactType == ImpactType::hit)
    {
        shapeL.set (sr, 400.0f, 0.0f, FilterType::highpass);
        shapeR.set (sr, 400.0f, 0.0f, FilterType::highpass);
    }

    auto* L = buf.getWritePointer (0);
    auto* R = buf.getWritePointer (1);
    double phase = 0.0;
    const double twoPi = juce::MathConstants<double>::twoPi;

    for (int i = 0; i < n; ++i)
    {
        const double t = (double) i / sr;
        const float tn = (float) i / (float) (n - 1);
        const float env = std::exp (-decayRate * tn);

        if (s.impactType == ImpactType::crash)
        {
            if (i % 8 == 0)
            {
                const float fc = 3000.0f + 9000.0f * std::exp (-(float) t / 0.15f);
                shapeL.set (sr, fc, 0.0f, FilterType::highpass);
                shapeR.set (sr, fc, 0.0f, FilterType::highpass);
            }
            L[i] = shapeL.process (crashL.next()) * env;
            R[i] = shapeR.process (crashR.next()) * env;
            continue;
        }

        const float f = endHz + (startHz - endHz) * std::exp (-(float) t / tauGlide);
        phase += twoPi * (double) f / sr;
        if (phase > twoPi) phase -= twoPi;
        const float body = std::tanh (1.6f * (float) std::sin (phase) * env) * 0.9f;

        const bool boom = s.impactType == ImpactType::boom;
        const float burstEnv = std::exp (-(float) t / (boom ? 0.03f : 0.06f)) * (boom ? 0.35f : 0.8f);
        L[i] = body + shapeL.process (burstL.next()) * burstEnv;
        R[i] = body + shapeR.process (burstR.next()) * burstEnv;
    }

    detail::applyWidth (buf, s.width);
    // Reverse: der Hall liegt innerhalb der Laenge und wird mit umgedreht (Reverse-Reverb-Swell)
    detail::applyReverb (buf, s.sampleRate, tail > 0 ? juce::jmax (s.reverbMix, 0.2f) : s.reverbMix, total);

    if (s.reverse)
    {
        detail::reverseBuffer (buf, n);
        detail::fadeIn (buf, 32);
    }
    else
    {
        detail::fadeIn (buf, 8);
        detail::fadeOut (buf, 64);
    }

    detail::normalise (buf, s.levelDb);
    return buf;
}

// Dieselbe Funktion wird fuer Vorhoeren und Export benutzt.
inline juce::AudioBuffer<float> render (const SweepSettings& s)
{
    return s.kind == Kind::impact ? renderImpact (s) : renderSweep (s);
}
} // namespace surge
