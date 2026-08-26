#include "TimelineRuler.h"
#include "VocLookAndFeel.h"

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
    g.setColour (juce::Colour (VocLookAndFeel::bgPanel));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);

    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.setFont (juce::FontOptions (11.0f));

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
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawLine (x, (float) getHeight() * 0.42f, x, (float) getHeight() - 2.0f, 1.0f);

        const int minutes = (int) (t / 60.0);
        const double seconds = t - minutes * 60.0;
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawText (juce::String::formatted ("%d:%05.2f", minutes, seconds),
                    (int) x + 4, 1, 64, getHeight() / 2,
                    juce::Justification::centredLeft, false);
    }

    const float px = (float) ((playheadSec - viewStartSec) / span * (double) getWidth());
    if (px >= 0.0f && px <= (float) getWidth())
    {
        g.setColour (juce::Colour (0xffe2c56a));
        g.drawLine (px, 2.0f, px, (float) getHeight() - 2.0f, 1.5f);
    }
}

void TimelineRuler::mouseDown (const juce::MouseEvent& e)
{
    const double span = viewEndSec - viewStartSec;
    const double sec = viewStartSec + ((double) e.x / (double) juce::jmax (1, getWidth())) * span;

    if (onSeek)
        onSeek (sec);
}

void TimelineRuler::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (onWheel == nullptr || getWidth() <= 0)
    {
        Component::mouseWheelMove (e, wheel);
        return;
    }

    const double span = juce::jmax (0.01, viewEndSec - viewStartSec);
    const double fraction = juce::jlimit (0.0, 1.0, (double) e.position.x / (double) getWidth());
    const double anchorSec = viewStartSec + fraction * span;
    onWheel (anchorSec, e, wheel);
}
