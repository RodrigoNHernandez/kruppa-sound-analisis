#include "PluginEditor.h"

namespace
{
juce::String formatValue (float v, const juce::String& unit)
{
    if (v <= ksa::kSilenceDb + 0.5f)
        return "-inf " + unit;
    return juce::String (v, 1) + " " + unit;
}

struct Cell
{
    const char* label;
    juce::String value;
    bool big;
};
}

KruppaEditor::KruppaEditor (KruppaProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    addAndMakeVisible (resetButton);
    resetButton.onClick = [this] { processor.getMeter().requestReset(); };

    setResizable (true, true);
    setResizeLimits (420, 300, 1000, 700);
    setSize (560, 380);
    startTimerHz (30);
}

KruppaEditor::~KruppaEditor()
{
    stopTimer();
}

void KruppaEditor::timerCallback()
{
    values = processor.getMeter().getValues();
    repaint();
}

void KruppaEditor::resized()
{
    resetButton.setBounds (getWidth() - 90, 12, 76, 26);
}

void KruppaEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff15171c));

    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (22.0f, juce::Font::bold)));
    g.drawText ("Kruppa Sound Analisis", 16, 10, getWidth() - 120, 30, juce::Justification::centredLeft);

    const Cell cells[] = {
        { "MOMENTARY",   formatValue (values.momentary, "LUFS"),    true  },
        { "SHORT-TERM",  formatValue (values.shortTerm, "LUFS"),    true  },
        { "INTEGRATED",  formatValue (values.integrated, "LUFS"),   true  },
        { "LRA",         juce::String (values.lra, 1) + " LU",       false },
        { "MOMENTARY MAX",  formatValue (values.momentaryMax, "LUFS"), false },
        { "SHORT-TERM MAX", formatValue (values.shortTermMax, "LUFS"), false },
        { "RMS",         formatValue (values.rms, "dBFS"),          false },
        { "PLR",         juce::String (values.plr, 1) + " dB",       false },
        { "SAMPLE PEAK", formatValue (values.samplePeak, "dBFS"),   false },
        { "TRUE PEAK",   formatValue (values.truePeak, "dBTP"),     false },
    };

    auto area = getLocalBounds().reduced (16).withTrimmedTop (44);
    auto topRow = area.removeFromTop (area.getHeight() * 40 / 100);
    area.removeFromTop (10);

    auto drawCell = [&g] (juce::Rectangle<int> r, const Cell& c, juce::Colour accent)
    {
        g.setColour (juce::Colour (0xff1f2229));
        g.fillRoundedRectangle (r.toFloat(), 8.0f);
        g.setColour (juce::Colours::grey);
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawText (c.label, r.reduced (10, 6).removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (accent);
        g.setFont (juce::Font (juce::FontOptions (c.big ? 26.0f : 18.0f, juce::Font::bold)));
        g.drawText (c.value, r.reduced (10, 6).withTrimmedTop (18), juce::Justification::centredLeft);
    };

    // Fila superior: los tres loudness principales
    const int gap = 10;
    const int w3 = (topRow.getWidth() - 2 * gap) / 3;
    for (int i = 0; i < 3; ++i)
    {
        drawCell (topRow.removeFromLeft (w3), cells[i], juce::Colour (0xff4fc3f7));
        topRow.removeFromLeft (gap);
    }

    // Resto: cuadricula de 2 filas x 4 columnas
    const int cols = 4, rows = 2;
    const int cw = (area.getWidth() - (cols - 1) * gap) / cols;
    const int ch = (area.getHeight() - (rows - 1) * gap) / rows;
    for (int i = 3; i < 10; ++i)
    {
        const int idx = i - 3;
        const int row = idx / cols, col = idx % cols;
        juce::Rectangle<int> r (area.getX() + col * (cw + gap), area.getY() + row * (ch + gap), cw, ch);

        // True Peak por encima de -1 dBTP se marca en rojo
        const bool hotTruePeak = (i == 9 && values.truePeak > -1.0f);
        drawCell (r, cells[i], hotTruePeak ? juce::Colour (0xffff5252) : juce::Colours::white);
    }
}
