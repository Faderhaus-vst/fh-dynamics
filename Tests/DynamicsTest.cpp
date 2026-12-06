// Messprogramm für FH Dynamics - läuft im Release-CI, Release nur wenn alles grün ist.
#include "DynamicsDsp.h"
#include "PbTest.h"
#include <memory>

using namespace pbtest;

namespace
{
    constexpr double sr = 48000.0;

    std::unique_ptr<DynamicsDsp> make()
    {
        auto d = std::make_unique<DynamicsDsp>();
        d->prepare (sr, 512, 2);
        return d;
    }

    Buffer stepTone (float loDb, float hiDb, double switchAt, double backAt, double seconds)
    {
        auto b = sine (1000.0, seconds, sr, 1.0f);
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr;
            const float g = juce::Decibels::decibelsToGain ((t >= switchAt && t < backAt) ? hiDb : loDb);
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, b.getSample (ch, i) * g);
        }
        return b;
    }

    /** Wert von 'get' nach jedem Block von 'hop' Samples. */
    template <typename Get>
    std::vector<float> trace (DynamicsDsp& d, Buffer& x, const DynamicsDsp::Settings& s, int hop, Get get)
    {
        std::vector<float> out;
        Buffer block (2, hop);
        for (int start = 0; start + hop <= x.getNumSamples(); start += hop)
        {
            for (int ch = 0; ch < 2; ++ch)
                block.copyFrom (ch, 0, x, ch, start, hop);
            d.process (block, s);
            out.push_back (get());
        }
        return out;
    }

    double msToReach (const std::vector<float>& v, int from, float a, float b, float fraction, int hop)
    {
        const float target = a + fraction * (b - a);
        for (int k = from; k < (int) v.size(); ++k)
            if ((b > a && v[(size_t) k] >= target) || (b < a && v[(size_t) k] <= target))
                return (k - from) * hop * 1000.0 / sr;
        return -1.0;
    }
}

int main()
{
    Report r ("FH Dynamics");

    // Kennlinie: Expander unten (-50, 1:2), Kompressor oben (-18, 3:1), Knie 6 dB
    {
        DynamicsDsp::Settings s;
        float worst = 0.0f;
        juce::String detail;
        for (float inDb : { -70.0f, -60.0f, -52.0f, -50.0f, -40.0f, -30.0f, -18.0f, -10.0f, 0.0f })
        {
            auto d = make();
            auto x = sine (1000.0, 1.5, sr, juce::Decibels::decibelsToGain (inDb));
            d->process (x, s);
            const float expected = DynamicsDsp::curveDb (inDb, s);
            const float got = peakDb (x, 60000, 12000);
            worst = juce::jmax (worst, std::abs (got - expected));
            detail << fmt (inDb, 0) << "->" << fmt (got, 1) << " ";
        }
        r.check (worst < 0.1f, "Kennlinie (Expander 1:2 unter -50, 3:1 über -18): Abweichung max. " + fmt (worst, 3) + " dB (" + detail.trim() + ")");
        r.check (near (DynamicsDsp::curveDb (-70.0f, s), -90.0f, 0.01f) && near (DynamicsDsp::curveDb (0.0f, s), -12.0f, 0.01f),
                 "Kennlinie rechnerisch: -70 -> -90 dB, 0 -> -12 dB");
    }

    // Zwischen den Schwellen: bitgenau, Latenz 0
    {
        auto d = make();
        DynamicsDsp::Settings s;
        auto x = sine (440.0, 0.5, sr, juce::Decibels::decibelsToGain (-30.0f));
        const auto original = x;
        d->process (x, s);
        float diff = 0.0f;
        // ab 0,2 s: am Anfang steigt der Ton aus der Stille und läuft kurz durch den Expander
        for (int i = 9600; i < x.getNumSamples(); ++i)
            diff = juce::jmax (diff, std::abs (x.getSample (0, i) - original.getSample (0, i)));
        r.check (diff == 0.0f, "zwischen den Schwellen: bitgenau, Latenz 0");
    }

    // Kompressor-Zeiten: Attack 5 ms, Release 100 ms (+10 ms Fenster)
    {
        auto d = make();
        DynamicsDsp::Settings s;
        s.lowRatio = 1.0f;
        s.highThresholdDb = -30.0f;
        s.highRatio = 20.0f;
        s.kneeDb = 0.0f;
        const int hop = 8;
        auto x = stepTone (-40.0f, -6.0f, 0.5, 1.5, 3.0);
        const auto c = trace (*d, x, s, hop, [&] { return d->getCompressionDb(); });
        const int on = (int) (0.5 * sr) / hop, off = (int) (1.5 * sr) / hop;
        const float hi = c[(size_t) off - 1];
        const double att = msToReach (c, on, 0.0f, hi, 0.632f, hop), rel = msToReach (c, off, hi, 0.0f, 0.632f, hop);
        r.check (std::abs (att - 5.0) < 0.4, "Kompressor Attack 5 ms gemessen " + fmt ((float) att, 2) + " ms");
        r.check (std::abs (rel - 110.0) < 1.0, "Kompressor Release 100 ms (+10 ms Fenster) gemessen " + fmt ((float) rel, 1) + " ms");
    }

    // Expander-Zeiten: aufgehen mit Attack, zugehen mit Release
    {
        auto d = make();
        DynamicsDsp::Settings s;
        s.lowThresholdDb = -40.0f;
        s.lowRatio = 3.0f;
        s.highThresholdDb = 0.0f;
        s.highRatio = 1.0f;
        s.kneeDb = 0.0f;
        s.attackMs = 2.0f;
        s.releaseMs = 200.0f;
        const int hop = 8;
        auto x = stepTone (-60.0f, -20.0f, 2.5, 3.5, 5.0);   // 2,5 s zu: Release ist ganz durch
        const auto e = trace (*d, x, s, hop, [&] { return d->getExpansionDb(); });
        const int on = (int) (2.5 * sr) / hop, off = (int) (3.5 * sr) / hop;
        const float closed = e[(size_t) on - 1];
        const double att = msToReach (e, on, closed, 0.0f, 0.632f, hop), rel = msToReach (e, off, 0.0f, closed, 0.632f, hop);
        r.check (near (closed, 40.0f, 0.05f), "Expander -60 dB bei -40, 1:3: Absenkung " + fmt (closed, 2) + " dB (soll 40)");
        r.check (std::abs (att - 2.0) < 0.4, "Expander geht auf in 2 ms (Attack) gemessen " + fmt ((float) att, 2) + " ms");
        r.check (std::abs (rel - 210.0) < 1.5, "Expander geht zu mit Release 200 ms (+10 ms Fenster) gemessen " + fmt ((float) rel, 1) + " ms");
    }

    // In +6 dB schiebt den Pegel in die Kennlinie, Out -6 dB, Mix 0 % = trocken (nur Out)
    {
        DynamicsDsp::Settings s;
        s.inputDb = 6.0f;
        s.outputDb = -6.0f;
        auto d = make();
        auto x = sine (1000.0, 1.5, sr, juce::Decibels::decibelsToGain (-12.0f));
        d->process (x, s);
        const float expected = DynamicsDsp::curveDb (-6.0f, s) - 6.0f;
        const float got = peakDb (x, 60000, 12000);
        r.check (near (got, expected, 0.1f), "In +6 / Out -6 bei -12 dB: " + fmt (got) + " dB (soll " + fmt (expected) + ")");

        s.mix = 0.0f;
        auto d2 = make();
        auto y = sine (1000.0, 1.5, sr, juce::Decibels::decibelsToGain (-12.0f));
        d2->process (y, s);
        const float dry = peakDb (y, 60000, 12000);
        r.check (near (dry, -18.0f, 0.05f), "Mix 0 %: trocken, nur Out -6 dB: " + fmt (dry) + " dB");
    }

    // Regler drehen: kein Sprung
    {
        auto d = make();
        auto x = sine (200.0, 2.0, sr, 0.5f);
        const int half = x.getNumSamples() / 2;
        juce::AudioBuffer<float> a (x.getArrayOfWritePointers(), 2, 0, half), b (x.getArrayOfWritePointers(), 2, half, half);
        DynamicsDsp::Settings s;
        s.highThresholdDb = 0.0f;
        s.attackMs = 0.1f;
        d->process (a, s);
        s.highThresholdDb = -40.0f;
        s.highRatio = 20.0f;
        s.inputDb = 12.0f;
        d->process (b, s);
        r.check (maxStep (x) < 0.05f, "Threshold/In springen: kein Sprung im Ausgang (größter Schritt " + fmt (maxStep (x), 4) + ")");
    }

    // Mono, keine ungültigen Werte, Stille bleibt still
    {
        auto d = make();
        DynamicsDsp::Settings s;
        auto m = sine (1000.0, 1.0, sr, 0.5f, 1);
        d->process (m, s);
        r.check (allFinite (m) && peak (m, 30000, 12000) > 0.1f, "Mono: läuft");

        auto d2 = make();
        s.lowThresholdDb = 0.0f;
        s.lowRatio = 8.0f;
        s.highThresholdDb = -60.0f;
        s.highRatio = 20.0f;
        s.inputDb = 24.0f;
        s.outputDb = 24.0f;
        s.attackMs = 0.1f;
        s.releaseMs = 10.0f;
        auto x = noise (1.0, sr, 1.0f);
        d2->process (x, s);
        r.check (allFinite (x), "extreme Einstellung, lautes Rauschen: keine ungültigen Werte");
        auto q = silence (1.0, sr);
        d2->process (q, s);
        r.check (peak (q) == 0.0f, "Stille bleibt still");
    }

    return r.finish();
}
