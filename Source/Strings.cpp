// FH Dynamics: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter (Host und Editor)
        { "param.lowThreshold",  "Low Thresh",  "Low Thresh" },
        { "param.lowRatio",      "Low Ratio",   "Low Ratio" },
        { "param.highThreshold", "High Thresh", "High Thresh" },
        { "param.highRatio",     "High Ratio",  "High Ratio" },
        { "param.attack",        "Attack",      "Attack" },
        { "param.release",       "Release",     "Release" },
        { "param.knee",          "Knee",        "Knee" },
        { "param.input",         "In",          "In" },
        { "param.output",        "Out",         "Out" },
        { "param.mix",           "Mix",         "Mix" },

        // Anzeige
        { "label.inputDb", "IN (dB)", "EIN (dB)" },
        { "label.curve", "Transfer curve", "Kennlinie" },
        { "label.high", "High", "High" },
        { "label.low",  "Low",  "Low" },
        { "tip.curve",   "Transfer curve: drag the handles on the knees sideways = thresholds, the outer handles up/down = ratios",
                         "Kennlinie: Griffe an den Knicken waagerecht ziehen = Thresholds, äußere Griffe senkrecht = Ratios" },
        // Anzeige (gemeinsame HistoryDisplay)
        { "label.legendIn", "In", "Ein" },
        { "label.legendOut", "Out", "Aus" },
        { "label.gainHistory", "Gain history", "Gain-Verlauf" },
        { "label.signal", "Signal", "Signal" },
        { "tip.history", "History: input after In (area), output (line)",
                         "Verlauf: Eingang nach In (Fläche), Ausgang (Linie)" },

        // Werks-Presets (Schlüssel = bisheriger deutscher Name)
        { "Gesang: Atmer leiser",      "Vocals: Softer Breaths",  "Gesang: Atmer leiser" },
        { "Gesang dicht",              "Dense Vocals",            "Gesang dicht" },
        { "Drums aufräumen",           "Clean Up Drums",          "Drums aufräumen" },
        { "Overheads eng",             "Tight Overheads",         "Overheads eng" },
        { "Raum weg",                  "Less Room",               "Raum weg" },
        { "Bass gleichmäßig",          "Even Bass",               "Bass gleichmäßig" },
        { "Mix: Rauschen und Spitzen", "Mix: Noise and Peaks",    "Mix: Rauschen und Spitzen" },
        { "Bus kleben",                "Bus Glue",                "Bus kleben" },
        { "Nur die Mitte",             "Only the Middle",         "Nur die Mitte" },
        { "Zerquetscht parallel",      "Parallel Crush",          "Zerquetscht parallel" },
    };
    return table;
}
