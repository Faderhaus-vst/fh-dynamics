#include "DynamicsDsp.h"

void DynamicsDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    detector.prepare ((int) std::lround (windowMs * 0.001 * sr));
    for (auto* v : { &lowT, &lowR, &highT, &highR, &knee, &mix })
        v->reset (sr, 0.05);
    inGain.reset (sr, 0.05);
    outGain.reset (sr, 0.05);
    reset();
}

void DynamicsDsp::reset()
{
    detector.reset();
    comp = 0.0f;
    expa = 0.0f;
    first = true;
}

void DynamicsDsp::process (juce::AudioBuffer<float>& buffer, const Settings& s)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int n = buffer.getNumSamples();
    if (numChannels <= 0 || n <= 0)
        return;

    const float targets[] = { s.lowThresholdDb, juce::jmax (1.0f, s.lowRatio), s.highThresholdDb, juce::jmax (1.0f, s.highRatio),
                              juce::jmax (0.0f, s.kneeDb), juce::jlimit (0.0f, 1.0f, s.mix) };
    juce::SmoothedValue<float>* values[] = { &lowT, &lowR, &highT, &highR, &knee, &mix };
    for (int k = 0; k < 6; ++k)
    {
        if (first)
            values[k]->setCurrentAndTargetValue (targets[k]);
        values[k]->setTargetValue (targets[k]);
    }
    const float gi = juce::Decibels::decibelsToGain (s.inputDb), go = juce::Decibels::decibelsToGain (s.outputDb);
    if (first)
    {
        inGain.setCurrentAndTargetValue (gi);
        outGain.setCurrentAndTargetValue (go);
    }
    inGain.setTargetValue (gi);
    outGain.setTargetValue (go);
    first = false;

    const float attack = dyn::coefficient (s.attackMs, sampleRate);
    const float release = dyn::coefficient (s.releaseMs, sampleRate);

    auto* l = buffer.getWritePointer (0);
    auto* r = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;
    float inMax = 0.0f, outMax = 0.0f, grMax = 0.0f;
    float lastLevel = 0.0f;

    Settings cur = s;

    for (int i = 0; i < n; ++i)
    {
        const float gIn = inGain.getNextValue();
        const float gOut = outGain.getNextValue();
        const float dl = l[i], dr = r != nullptr ? r[i] : 0.0f;
        const float wl = dl * gIn, wr = dr * gIn;

        const float x = juce::jmax (std::abs (wl), std::abs (wr));
        inMax = juce::jmax (inMax, x);
        const float level = detector.push (x);
        lastLevel = level;

        cur.lowThresholdDb = lowT.getNextValue();
        cur.lowRatio = lowR.getNextValue();
        cur.highThresholdDb = highT.getNextValue();
        cur.highRatio = highR.getNextValue();
        cur.kneeDb = knee.getNextValue();
        const float m = mix.getNextValue();

        const float levelDb = dyn::toDb (level);
        const float tc = compressionDb (levelDb, cur);
        const float te = expansionDb (levelDb, cur);

        comp = tc + (tc > comp ? attack : release) * (comp - tc);   // mehr Absenkung = Attack
        if (comp < 1.0e-5f)
            comp = 0.0f;
        expa = te + (te < expa ? attack : release) * (expa - te);   // aufgehen = Attack
        if (expa < 1.0e-5f)
            expa = 0.0f;
        grMax = juce::jmax (grMax, comp + expa);

        const float g = dyn::fromDb (-(comp + expa));
        const auto apply = [g, m, gOut] (float dry, float in)
        {
            const float wet = in * g;
            const float y = m >= 1.0f ? wet : (m <= 0.0f ? dry : dry + m * (wet - dry));
            return y * gOut;
        };

        l[i] = apply (dl, wl);
        float o = std::abs (l[i]);
        if (r != nullptr)
        {
            r[i] = apply (dr, wr);
            o = juce::jmax (o, std::abs (r[i]));
        }
        outMax = juce::jmax (outMax, o);
    }

    dyn::Meter::raise (meter.input, inMax);
    dyn::Meter::raise (meter.output, outMax);
    dyn::Meter::raise (meter.reduction, grMax);
    curveInputDb.store (dyn::toDb (lastLevel));
    curveOutputDb.store (dyn::toDb (lastLevel) - comp - expa);
}
