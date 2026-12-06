#include "PbPlugin.h"
#include "DynamicsDsp.h"
#include "DynDemo.h"

using namespace juce;

/** FH Dynamics: Kompressor + Expander in einer Kennlinie zum Ziehen - ohne Latenz. */
class DynamicsProcessor : public pb::Processor
{
public:
    DynamicsProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (pb::dbParam ("lowThreshold", "param.lowThreshold", -80.0f, 0.0f, -50.0f));
        layout.add (pb::floatParam ("lowRatio", "param.lowRatio", 1.0f, 8.0f, 2.0f, ": 1", 2.5f, 1));
        layout.add (pb::dbParam ("highThreshold", "param.highThreshold", -60.0f, 0.0f, -18.0f));
        layout.add (pb::floatParam ("highRatio", "param.highRatio", 1.0f, 20.0f, 3.0f, ": 1", 4.0f, 1));
        layout.add (pb::msParam ("attack", "param.attack", 0.1f, 100.0f, 5.0f));
        layout.add (pb::msParam ("release", "param.release", 10.0f, 1000.0f, 100.0f));
        layout.add (pb::dbParam ("knee", "param.knee", 0.0f, 24.0f, 6.0f));
        layout.add (pb::dbParam ("input", "param.input", -24.0f, 24.0f, 0.0f));
        layout.add (pb::dbParam ("output", "param.output", -24.0f, 24.0f, 0.0f));
        layout.add (pb::percentParam ("mix", "param.mix", 1.0f));
        return layout;
    }

    Colour getPluginColour() const override { return Colour (0xffe0569b); }   // Schema §4: Dynamics

    StringArray getEditorParameters() const override
    {
        return { "lowThreshold", "lowRatio", "highThreshold", "highRatio", "attack", "release", "knee", "input", "output", "mix" };
    }
    Point<int> getEditorSize() const override { return { 980, 400 }; }

    // Werks-Presets: je Kategorie von sanft bis extrem. Nur Abweichungen vom Standard
    // (Low -50 dB 2:1, High -18 dB 3:1, Attack 5, Release 100, Knee 6, In/Out 0, Mix 100 %).
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Gesang", "Gesang: Atmer leiser",    { { "lowThreshold", -48 }, { "lowRatio", 1.6f }, { "highThreshold", -20 }, { "highRatio", 2.5f }, { "release", 120 }, { "knee", 9 }, { "output", 2 } } },
            { "Gesang", "Gesang dicht",                { { "lowThreshold", -55 }, { "lowRatio", 2 },    { "highThreshold", -24 }, { "highRatio", 5 },    { "attack", 3 }, { "release", 80 }, { "knee", 6 }, { "output", 5 } } },

            { "Drums", "Drums aufräumen",              { { "lowThreshold", -40 }, { "lowRatio", 3 },    { "highThreshold", -14 }, { "highRatio", 2 },    { "attack", 15 }, { "release", 80 }, { "knee", 4 } } },
            { "Drums", "Overheads eng",                { { "lowThreshold", -36 }, { "lowRatio", 2.5f }, { "highThreshold", -18 }, { "highRatio", 4 },    { "attack", 8 }, { "release", 60 }, { "knee", 3 }, { "output", 3 } } },
            { "Drums", "Raum weg",                     { { "lowThreshold", -30 }, { "lowRatio", 6 },    { "highThreshold", -12 }, { "highRatio", 1.5f }, { "attack", 2 }, { "release", 50 }, { "knee", 2 } } },

            { "Bass", "Bass gleichmäßig",          { { "lowThreshold", -60 }, { "lowRatio", 1.5f }, { "highThreshold", -22 }, { "highRatio", 4 },    { "attack", 12 }, { "release", 150 }, { "knee", 8 }, { "output", 3 } } },

            { "Bus", "Mix: Rauschen und Spitzen",      { { "lowThreshold", -65 }, { "lowRatio", 1.5f }, { "highThreshold", -10 }, { "highRatio", 1.8f }, { "attack", 30 }, { "release", 200 }, { "knee", 12 }, { "output", 1 } } },
            { "Bus", "Bus kleben",                     { { "lowThreshold", -70 }, { "lowRatio", 1.2f }, { "highThreshold", -16 }, { "highRatio", 2.5f }, { "attack", 25 }, { "release", 180 }, { "knee", 10 }, { "output", 2 } } },

            { "Kreativ", "Nur die Mitte",          { { "lowThreshold", -30 }, { "lowRatio", 5 },    { "highThreshold", -20 }, { "highRatio", 10 },   { "attack", 1 }, { "release", 60 }, { "knee", 0 }, { "output", 6 } } },
            { "Kreativ", "Zerquetscht parallel",       { { "lowThreshold", -80 }, { "lowRatio", 1 },    { "highThreshold", -36 }, { "highRatio", 20 },   { "attack", 0.5f }, { "release", 150 }, { "knee", 0 }, { "output", 6 }, { "mix", 40 } } },
        };
    }

    std::unique_ptr<Component> createDisplay() override;

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override { dsp.process (buffer, settings()); }

    DynamicsDsp::Settings settings() const
    {
        DynamicsDsp::Settings s;
        s.lowThresholdDb = param ("lowThreshold");
        s.lowRatio = param ("lowRatio");
        s.highThresholdDb = param ("highThreshold");
        s.highRatio = param ("highRatio");
        s.attackMs = param ("attack");
        s.releaseMs = param ("release");
        s.kneeDb = param ("knee");
        s.inputDb = param ("input");
        s.outputDb = param ("output");
        s.mix = param ("mix");
        return s;
    }

    DynamicsDsp dsp;
};

/** Kennlinie (Eingang -> Ausgang) im Alu-Look mit vier Griffen zum Ziehen.
      Griffe auf den Knicken:  waagerecht = Low/High Threshold
      äußere Griffe:           senkrecht  = Low Ratio (20 dB unter Low Threshold) / High Ratio (bei 0 dB)
    Der Punkt zeigt den aktuellen Pegel auf der Kennlinie. Farben nur aus dem Alu-Theme oder pc. */
class CurveDisplay : public pb::Display, public SettableTooltipClient, private Timer
{
public:
    explicit CurveDisplay (DynamicsProcessor& p) : processor (p)
    {
        pb::setTooltipKey (*this, "tip.curve");
        startTimerHz (30);
    }

    ~CurveDisplay() override { stopTimer(); }

    Point<float> dot { -100.0f, -100.0f };

    void paintBackground (Graphics& g, Rectangle<float>, const ds::AluTheme& t, Colour) override
    {
        const auto plot = plotArea();

        // Raster alle 20 dB in beide Richtungen, Skala unter dem Feld
        g.setFont (ds::alu::scaleFont());
        for (float db = 0.0f; db >= minDb; db -= 20.0f)
        {
            g.setColour (db == 0.0f ? t.gridStrong : t.grid);
            g.fillRect (Rectangle<float> (plot.getX(), yFor (db), plot.getWidth(), 1.0f));
            g.fillRect (Rectangle<float> (xFor (db), plot.getY(), 1.0f, plot.getHeight()));
            if (db > minDb)
            {
                g.setColour (t.scale);
                g.drawText (ds::alu::withRealMinus (String (roundToInt (db))),
                            Rectangle<float> (xFor (db) - 16.0f, plot.getBottom() + 2.0f, 32.0f, 13.0f), Justification::centred);
            }
        }

        // 1:1-Diagonale
        g.setColour (t.gridStrong);
        g.drawLine ({ plot.getBottomLeft(), plot.getTopRight() }, 1.0f);

        g.setColour (t.scale);
        g.setFont (ds::alu::font (10.0f));
        g.drawText (ds::alu::upper (pb::tr ("label.curve")), Rectangle<float> (plot.getX() + 6.0f, plot.getY() + 4.0f, 120.0f, 12.0f), Justification::centredLeft);
        g.drawText (pb::tr ("label.inputDb"), Rectangle<float> (plot.getRight() - 126.0f, plot.getBottom() - 16.0f, 120.0f, 12.0f), Justification::centredRight);
    }

    void paintContent (Graphics& g, Rectangle<float>, const ds::AluTheme& t, Colour pc) override
    {
        const auto plot = plotArea();
        const auto s = processor.settings();

        Path curve;
        for (float x = plot.getX(); x <= plot.getRight() + 0.01f; x += 1.0f)
        {
            const float in = minDb + (x - plot.getX()) / plot.getWidth() * -minDb;
            const float y = yFor (DynamicsDsp::curveDb (in, s));
            if (x == plot.getX()) curve.startNewSubPath (x, y);
            else                  curve.lineTo (x, y);
        }

        {
            Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (plot.expanded (2.0f).toNearestInt());
            ds::alu::strokeGlow (g, curve, pc, 2.0f, 2.2f);

            if (dot.x > minDb + 1.0f)
            {
                g.setColour (t.readout);
                g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ xFor (dot.x), yFor (dot.y) }));
            }
        }

        for (int h = 0; h < 4; ++h)
        {
            const bool hot = h == hovered || h == dragging;
            ds::alu::drawHandle (g, handlePos (h, s), hot ? t.readout : pc, t);
        }
    }

    void mouseMove (const MouseEvent& e) override
    {
        const int h = handleAt (e.position);
        if (h != hovered)
        {
            hovered = h;
            setMouseCursor (h < 0 ? MouseCursor::NormalCursor : (h < 2 ? MouseCursor::LeftRightResizeCursor : MouseCursor::UpDownResizeCursor));
            repaint();
        }
    }

    void mouseExit (const MouseEvent&) override { hovered = -1; repaint(); }
    void mouseDown (const MouseEvent& e) override { dragging = handleAt (e.position); }
    void mouseUp (const MouseEvent&) override { dragging = -1; repaint(); }

    void mouseDrag (const MouseEvent& e) override
    {
        if (dragging < 0)
            return;
        const auto s = processor.settings();
        const float px = jlimit (minDb, 0.0f, dbForX (e.position.x));
        const float py = jlimit (minDb, 0.0f, dbForY (e.position.y));

        switch (dragging)
        {
            case 0: dyn::setParameter (processor.params, "lowThreshold", jmin (px, s.highThresholdDb)); break;
            case 1: dyn::setParameter (processor.params, "highThreshold", jmax (px, jmax (-60.0f, s.lowThresholdDb))); break;
            case 2:
            {
                // Griff 20 dB unter Low Threshold: Ausgang = x - (R - 1) * (T - x)
                const float x = lowRatioX (s), span = s.lowThresholdDb - x;
                if (span > 1.0f)
                    dyn::setParameter (processor.params, "lowRatio", jlimit (1.0f, 8.0f, 1.0f + (x - py) / span));
                break;
            }
            case 3:
            {
                // rechtes Ende (0 dB): Ausgang = T + (0 - T) / R
                const float t = s.highThresholdDb;
                const float y = jmax (py, t + 0.01f);
                if (t < -0.5f)
                    dyn::setParameter (processor.params, "highRatio", jlimit (1.0f, 20.0f, -t / (y - t)));
                break;
            }
            default: break;
        }
        repaint();
    }

private:
    static constexpr float minDb = -80.0f;

    /** Feld in der Mulde: 14 px Rand, unten Platz für die Skala. */
    Rectangle<float> plotArea() const { return wellArea().reduced (14.0f).withTrimmedBottom (14.0f); }

    float xFor (float db) const { auto p = plotArea(); return p.getX() + (db - minDb) / -minDb * p.getWidth(); }
    float yFor (float db) const { auto p = plotArea(); return p.getBottom() - (db - minDb) / -minDb * p.getHeight(); }
    float dbForX (float x) const { auto p = plotArea(); return minDb + (x - p.getX()) / p.getWidth() * -minDb; }
    float dbForY (float y) const { auto p = plotArea(); return minDb + (p.getBottom() - y) / p.getHeight() * -minDb; }

    /** Eingangspegel des Low-Ratio-Griffs: 20 dB unter Low Threshold (höchstens bis zum linken Rand). */
    static float lowRatioX (const DynamicsDsp::Settings& s) { return jmax (minDb, s.lowThresholdDb - 20.0f); }

    Point<float> handlePos (int h, const DynamicsDsp::Settings& s) const
    {
        auto plain = s;
        plain.kneeDb = 0.0f;   // Griffe auf den Knick-Punkten der harten Kennlinie
        switch (h)
        {
            case 0:  return { xFor (s.lowThresholdDb), yFor (DynamicsDsp::curveDb (s.lowThresholdDb, plain)) };
            case 1:  return { xFor (s.highThresholdDb), yFor (DynamicsDsp::curveDb (s.highThresholdDb, plain)) };
            case 2:
            {
                const float x = lowRatioX (s);
                return { xFor (x), yFor (jmax (minDb, x - (s.lowRatio - 1.0f) * (s.lowThresholdDb - x))) };
            }
            default: return { xFor (0.0f), yFor (s.highThresholdDb - s.highThresholdDb / s.highRatio) };
        }
    }

    int handleAt (Point<float> p) const
    {
        const auto s = processor.settings();
        for (int h = 0; h < 4; ++h)
            if (handlePos (h, s).getDistanceFrom (p) < 10.0f)
                return h;
        return -1;
    }

    void timerCallback() override
    {
        if (! dyn::demoRequested())
            dot = { processor.dsp.curveInputDb.load(), processor.dsp.curveOutputDb.load() };
        repaint();
    }

    DynamicsProcessor& processor;
    int hovered = -1, dragging = -1;
};

/** Anzeige: durchsichtige Gruppe aus zwei Mulden - links die quadratische Kennlinie, rechts der Verlauf. */
class TransferDisplay : public Component
{
public:
    explicit TransferDisplay (DynamicsProcessor& p) : curve (p)
    {
        setInterceptsMouseClicks (false, true);
        history = std::make_unique<pb::HistoryDisplay> ([&p] { return dyn::takeFrame (p.dsp.meter); });
        history->showMeter = false;   // Soll-Bild: kein GR-Meter, Pegelskala rechts
        // 7a: Linien HIGH und LOW (gestrichelt in pc, zum Ziehen)
        history->lines.push_back ({ "label.high", [&p] { return p.param ("highThreshold"); },
                                    [&p] (float db) { dyn::setParameter (p.params, "highThreshold", jlimit (-60.0f, 0.0f, db)); } });
        history->lines.push_back ({ "label.low", [&p] { return p.param ("lowThreshold"); },
                                    [&p] (float db) { dyn::setParameter (p.params, "lowThreshold", jlimit (-80.0f, 0.0f, db)); } });
        pb::setTooltipKey (*history, "tip.history");
        addAndMakeVisible (curve);
        addAndMakeVisible (*history);

        if (dyn::demoRequested())
        {
            auto demo = std::make_unique<DynamicsDsp>();
            demo->prepare (48000.0, 1600, 2);
            const auto s = p.settings();
            history->fill (dyn::demoFrames ([&] (AudioBuffer<float>& b) { demo->process (b, s); },
                                            [&] { return dyn::takeFrame (demo->meter); }));
            curve.dot = { demo->curveInputDb.load(), demo->curveOutputDb.load() };
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        curve.setBounds (r.removeFromLeft (r.getHeight()));   // quadratische Kennlinie links
        r.removeFromLeft (12);
        history->setBounds (r);
    }

private:
    CurveDisplay curve;
    std::unique_ptr<pb::HistoryDisplay> history;
};

std::unique_ptr<Component> DynamicsProcessor::createDisplay() { return std::make_unique<TransferDisplay> (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DynamicsProcessor(); }
