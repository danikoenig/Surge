#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

namespace surge
{
enum class Kind { rise = 0, fall };
enum class NoiseType { white = 0, pink, brown };
enum class FilterType { lowpass = 0, bandpass, highpass };

struct SweepSettings
{
    Kind kind = Kind::rise;
    double sampleRate = 48000.0;
    double bpm = 120.0;
    double beats = 4.0;         // Laenge in Beats (Viertel)
    NoiseType noise = NoiseType::white;
    FilterType filter = FilterType::lowpass;
    float cutStartHz = 200.0f;
    float cutEndHz = 12000.0f;
    float resonance = 0.3f;     // 0..1, gilt fuer Sweep-Filter und DJ-Filter
    float curve = 0.0f;         // -1..1
    float width = 1.0f;         // 0..1
    float djFilter = 0.0f;      // -1..1: links Lowpass (dumpfer), Mitte aus, rechts Highpass (weniger Bass)
    float levelDb = -1.0f;      // Spitzenpegel nach Normalisierung
    int seed = 1;

    bool isRise() const noexcept { return kind == Kind::rise; }

    bool operator== (const SweepSettings& o) const noexcept
    {
        return kind == o.kind && sampleRate == o.sampleRate && bpm == o.bpm && beats == o.beats
            && noise == o.noise && filter == o.filter && cutStartHz == o.cutStartHz
            && cutEndHz == o.cutEndHz && resonance == o.resonance && curve == o.curve
            && width == o.width && djFilter == o.djFilter && levelDb == o.levelDb && seed == o.seed;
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

// DJ-Filter: negativ = Lowpass (bis ca. 80 Hz), positiv = Highpass (bis ca. 8 kHz), um die Mitte aus.
inline void applyDjFilter (juce::AudioBuffer<float>& buf, double sr, float amount, float resonance)
{
    if (std::abs (amount) < 0.02f)
        return;
    const bool lowpass = amount < 0.0f;
    const float a = juce::jlimit (0.0f, 1.0f, std::abs (amount));
    const float fc = lowpass ? 20000.0f * std::pow (80.0f / 20000.0f, a)
                             : 20.0f * std::pow (8000.0f / 20.0f, a);
    const auto type = lowpass ? FilterType::lowpass : FilterType::highpass;
    for (int c = 0; c < 2; ++c)
    {
        Svf f;
        f.set (sr, fc, resonance, type);
        auto* d = buf.getWritePointer (c);
        for (int i = 0; i < buf.getNumSamples(); ++i)
            d[i] = f.process (d[i]);
    }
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

} // namespace detail

// Riser / Downlifter: Rauschen durch einen Filter-Sweep mit Lautstaerkeverlauf, danach DJ-Filter.
inline juce::AudioBuffer<float> render (const SweepSettings& s)
{
    const int n = mainSamples (s);
    juce::AudioBuffer<float> buf (2, n);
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
    detail::applyDjFilter (buf, s.sampleRate, s.djFilter, s.resonance);

    detail::fadeIn (buf, 32);
    // Der Riser endet bewusst hart auf der Zielposition, der Downlifter blendet am Ende kurz aus.
    if (! rise)
        detail::fadeOut (buf, 64);

    detail::normalise (buf, s.levelDb);
    return buf;
}
} // namespace surge
