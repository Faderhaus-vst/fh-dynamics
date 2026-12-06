#pragma once

#include "DynCore.h"

/**
    DSP von FH Dynamics: Kompressor oben + Expander unten in einer Kennlinie, ohne Latenz, Kanäle gekoppelt.

      In -> Pegel (Spitze, 10 ms gleitendes Maximum) -> zwei Regelungen -> Mix gegen trocken -> Out

      oben:  über High Threshold wird mit High Ratio verdichtet (1:1 .. 20:1)
             Absenkung steigt mit Attack, fällt mit Release
      unten: unter Low Threshold wird mit Low Ratio abwärts expandiert (1:1 .. 1:8, höchstens 60 dB)
             Gain geht mit Attack auf (Pegel steigt), mit Release zu (Pegel fällt)
      Knee gilt für beide Knicke.

    Zwischen den Schwellen (außerhalb der Knie), In/Out 0 dB, Mix 100 %: Ausgang bitgenau der Eingang.
    Alle Pegel-Regler über 50 ms geglättet.
*/
class DynamicsDsp
{
public:
    struct Settings
    {
        float lowThresholdDb = -50.0f;
        float lowRatio = 2.0f;        // Expander 1:x
        float highThresholdDb = -18.0f;
        float highRatio = 3.0f;       // Kompressor x:1
        float attackMs = 5.0f;
        float releaseMs = 100.0f;
        float kneeDb = 6.0f;
        float inputDb = 0.0f;
        float outputDb = 0.0f;
        float mix = 1.0f;
    };

    static constexpr double windowMs = 10.0;
    static constexpr float maxExpansionDb = 60.0f;

    static float compressionDb (float levelDb, const Settings& s) noexcept
    {
        return dyn::compressDb (levelDb, s.highThresholdDb, s.highRatio, s.kneeDb);
    }
    static float expansionDb (float levelDb, const Settings& s) noexcept
    {
        return juce::jmin (maxExpansionDb, dyn::expandDb (levelDb, s.lowThresholdDb, s.lowRatio, s.kneeDb));
    }

    /** Statische Kennlinie (ohne In/Out/Mix): Ausgangspegel für einen Eingangspegel in dBFS. */
    static float curveDb (float levelDb, const Settings& s) noexcept
    {
        return levelDb - compressionDb (levelDb, s) - expansionDb (levelDb, s);
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();
    void process (juce::AudioBuffer<float>&, const Settings&);

    float getCompressionDb() const noexcept { return comp; }   // für Tests
    float getExpansionDb() const noexcept   { return expa; }

    dyn::Meter meter;                    // input = Pegel nach In (für den Punkt auf der Kennlinie)
    std::atomic<float> curveInputDb { -100.0f }, curveOutputDb { -100.0f };   // aktueller Punkt auf der Kennlinie

private:
    double sampleRate = 44100.0;
    bool first = true;
    dyn::SlidingMax detector;
    float comp = 0.0f, expa = 0.0f;
    juce::SmoothedValue<float> lowT, lowR, highT, highR, knee, mix;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGain { 1.0f }, outGain { 1.0f };
};
