#include "TimelineRuler.h"

void TimelineRuler::setVisibleRange (double startSec, double endSec)
{
    viewStartSec = startSec;
    viewEndSec = juce::jmax (startSec + 0.01, endSec);
    repaint();
}

void TimelineRuler::setPlayheadSeconds (double seconds)
{
    playheadSec = seconds;
    repaint();
}

void TimelineRuler::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff141414));
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.setFont (12.0f);

    const double span = viewEndSec - viewStartSec;
    double step = 1.0;

    if (span > 120.0)      step = 10.0;
    else if (span > 60.0)  step = 5.0;
    else if (span > 20.0)  step = 2.0;
    else if (span > 5.0)   step = 1.0;
    else if (span > 2.0)   step = 0.5;
    else                   step = 0.25;

    const double first = std::ceil (viewStartSec / step) * step;

    for (double t = first; t <= viewEndSec + 1.0e-6; t += step)
    {
        const float x = (float) ((t - viewStartSec) / span * (double) getWidth());
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawLine (x, (float) getHeight() * 0.45f, x, (float) getHeight(), 1.0f);

        const int minutes = (int) (t / 60.0);
        const double seconds = t - minutes * 60.0;
        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.drawText (juce::String::formatted ("%d:%05.2f", minutes, seconds),
                    (int) x + 3, 0, 70, getHeight() / 2,
                    juce::Justification::centredLeft, false);
    }

    const float px = (float) ((playheadSec - viewStartSec) / span * (double) getWidth());
    if (px >= 0.0f && px <= (float) getWidth())
    {
        g.setColour (juce::Colour (0xffffcc66));
        g.drawLine (px, 0.0f, px, (float) getHeight(), 1.5f);
    }
}

void TimelineRuler::mouseDown (const juce::MouseEvent& e)
{
    const double span = viewEndSec - viewStartSec;
    const double sec = viewStartSec + ((double) e.x / (double) juce::jmax (1, getWidth())) * span;

    if (onSeek)
        onSeek (sec);
}
