#include "TimelineRuler.h"
#include "MixcraftStyle.h"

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

void TimelineRuler::setTempoGrid (const TempoGrid& grid)
{
    tempo = grid;
    repaint();
}

void TimelineRuler::setLoopRange (double startSec, double endSec, bool enabled)
{
    loopStartSec = startSec;
    loopEndSec = endSec;
    loopEnabled = enabled;
    repaint();
}

double TimelineRuler::xToSeconds (float x) const
{
    const double span = viewEndSec - viewStartSec;
    return viewStartSec + ((double) juce::jlimit (0.0f, (float) getWidth(), x) / (double) juce::jmax (1, getWidth())) * span;
}

float TimelineRuler::secondsToX (double sec) const
{
    return (float) ((sec - viewStartSec) / (viewEndSec - viewStartSec) * (double) getWidth());
}

void TimelineRuler::paint (juce::Graphics& g)
{
    const auto w = (float) getWidth();
    const auto h = (float) getHeight();
    constexpr float stripHeight = 6.0f;
    const float stripY = h - stripHeight - 1.0f;
    const float numberTop = stripY - 15.0f;

    g.fillAll (juce::Colour (MixcraftStyle::ruler));

    // Loop range (or the one being dragged) as a band above the numbers
    {
        const double a = draggingLoop ? juce::jmin (dragStartSec, dragEndSec) : loopStartSec;
        const double b = draggingLoop ? juce::jmax (dragStartSec, dragEndSec) : loopEndSec;

        if (b > a)
        {
            const float x1 = secondsToX (a), x2 = secondsToX (b);
            g.setColour (juce::Colour (MixcraftStyle::active).withAlpha ((loopEnabled || draggingLoop) ? 0.75f : 0.3f));
            const float width = juce::jmax (1.0f, x2 - x1);
            g.fillRect (juce::Rectangle<float> (x1, 2.0f, width, 8.0f));
            if (loopEnabled || draggingLoop)
            {
                g.setColour (juce::Colour (0xff58baff).withAlpha (0.24f));
                g.fillRect (x1, 10.0f, width, stripY - 10.0f);
                g.setColour (juce::Colour (0xff76caff));
                for (float x : { x1, x2 })
                    g.fillRect (x, 2.0f, 2.0f, stripY - 2.0f);
            }
        }
    }

    // Song start flag, like Mixcraft's "Start" marker
    {
        const float x = secondsToX (-tempo.songOffsetSec);
        g.setColour (juce::Colour (0xff3a9a8a));
        g.fillRect (x, 2.0f, 1.0f, numberTop - 2.0f);
        juce::Path flag;
        flag.addTriangle (x + 1.0f, 2.0f, x + 1.0f, 10.0f, x + 8.0f, 6.0f);
        g.fillPath (flag);
        g.setColour (juce::Colours::white);
        g.setFont (MixcraftStyle::font (12.0f));
        g.drawText ("Start", juce::Rectangle<float> (x + 10.0f, 0.0f, 60.0f, 12.0f), juce::Justification::centredLeft, false);

        if (tempo.isValid())
            g.drawText (juce::String (tempo.bpm, 1) + " " + juce::String (tempo.beatsPerBar) + "/4",
                        juce::Rectangle<float> (x + 3.0f, 12.0f, 80.0f, 12.0f), juce::Justification::centredLeft, false);
    }

    g.setFont (MixcraftStyle::font (12.0f));

    if (tempo.isValid())
    {
        // Mixcraft labels every bar when there is room, otherwise every 4th
        const double pxPerBar = tempo.beatSec() * tempo.beatsPerBar / juce::jmax (0.01, viewEndSec - viewStartSec) * (double) w;
        const int labelEvery = pxPerBar > 36.0 ? 1 : pxPerBar > 9.0 ? 4 : pxPerBar > 2.5 ? 16 : 64;

        tempo.forEachLine (viewStartSec, viewEndSec, w, [&] (double t, long long beat)
        {
            const float x = secondsToX (t);
            const bool isBar = beat % tempo.beatsPerBar == 0;
            const auto bar = beat / tempo.beatsPerBar;

            if (! isBar)
            {
                g.setColour (juce::Colour (0xff474747));
                g.fillRect (x, stripY - 3.0f, 1.0f, 3.0f);
                return;
            }

            const bool labelled = bar % labelEvery == 0;
            g.setColour (juce::Colour (labelled ? 0xffbcbcbc : 0xff616161));
            g.fillRect (x, labelled ? numberTop + 2.0f : stripY - 5.0f, 1.0f, labelled ? stripY - numberTop - 2.0f : 5.0f);

            if (labelled)
            {
                g.setColour (juce::Colours::white);
                g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x + 2.0f, numberTop, 40.0f, 14.0f),
                            juce::Justification::centredLeft, false);
            }
        });
    }
    else
    {
        const double span = viewEndSec - viewStartSec;
        const double step = span > 120.0 ? 10.0 : span > 60.0 ? 5.0 : span > 20.0 ? 2.0 : span > 5.0 ? 1.0 : span > 2.0 ? 0.5 : 0.25;

        for (double t = std::ceil (viewStartSec / step) * step; t <= viewEndSec + 1.0e-6; t += step)
        {
            const float x = secondsToX (t);
            g.setColour (juce::Colour (0xffbcbcbc));
            g.fillRect (x, numberTop + 2.0f, 1.0f, stripY - numberTop - 2.0f);

            const int minutes = (int) (t / 60.0);
            g.setColour (juce::Colours::white);
            g.drawText (juce::String::formatted (step < 1.0 ? "%d:%04.1f" : "%d:%02.0f", minutes, t - minutes * 60.0),
                        juce::Rectangle<float> (x + 2.0f, numberTop, 60.0f, 14.0f), juce::Justification::centredLeft, false);
        }
    }

    // The blue bar along the bottom of Mixcraft's ruler
    juce::ColourGradient strip (juce::Colour (0xff2666c4), 0.0f, stripY,
                                juce::Colour (0xff2d3847), 0.0f, stripY + stripHeight, false);
    g.setGradientFill (strip);
    g.fillRect (0.0f, stripY, w, stripHeight);
    g.setColour (juce::Colour (MixcraftStyle::gridBeat));
    g.fillRect (0.0f, h - 1.0f, w, 1.0f);

    const float px = secondsToX (playheadSec);

    if (px >= -6.0f && px <= w + 6.0f)
    {
        MixcraftStyle::paintPlayhead (g, px, 0.0f, h);
        juce::Path head;
        head.addTriangle (px - 5.0f, numberTop - 6.0f, px + 6.0f, numberTop - 6.0f, px + 0.5f, numberTop);
        g.setColour (juce::Colour (MixcraftStyle::playhead));
        g.fillPath (head);
    }
}

void TimelineRuler::mouseDown (const juce::MouseEvent& e)
{
    draggingLoop = false;
    dragStartSec = dragEndSec = xToSeconds ((float) e.x);
}

void TimelineRuler::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 4)
        return;

    draggingLoop = true;
    dragEndSec = xToSeconds ((float) e.x);
    repaint();
}

void TimelineRuler::mouseUp (const juce::MouseEvent& e)
{
    if (draggingLoop)
    {
        draggingLoop = false;
        dragEndSec = xToSeconds ((float) e.x);
        auto a = juce::jmax (0.0, juce::jmin (dragStartSec, dragEndSec));
        auto b = juce::jmax (dragStartSec, dragEndSec);

        if (snapSeconds != nullptr && ! e.mods.isAltDown())
        {
            a = snapSeconds (a);
            b = snapSeconds (b);
        }

        if (b > a && onLoopRangeDragged)
            onLoopRangeDragged (a, b);

        repaint();
        return;
    }

    if (onSeek)
        onSeek (dragStartSec);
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
