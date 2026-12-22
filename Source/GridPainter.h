#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

//==============================================================================
/** Tempo grid shared by the ruler and lanes. Beats are counted from song start. */
struct TempoGrid
{
    double bpm = 0.0;
    int beatsPerBar = 4;
    double songOffsetSec = 0.0;   // song time at timeline 0

    bool isValid() const noexcept { return bpm > 0.0; }
    double beatSec() const noexcept { return 60.0 / bpm; }

    /** Calls fn (timelineSec, beatIndexFromSongStart) for every beat in view,
        or every bar when beats would be too dense. */
    template <typename Fn>
    void forEachLine (double viewStartSec, double viewEndSec, float widthPx, Fn&& fn) const
    {
        if (! isValid() || widthPx <= 0.0f)
            return;

        const double span = juce::jmax (0.01, viewEndSec - viewStartSec);
        const double pxPerBeat = beatSec() / span * (double) widthPx;
        int step = 1;

        if (pxPerBeat < 6.0)
            step = beatsPerBar;

        if (pxPerBeat * step < 6.0)
            return;

        const auto first = (long long) std::ceil ((viewStartSec + songOffsetSec) / (beatSec() * step)) * step;

        for (auto k = first;; k += step)
        {
            const double t = (double) k * beatSec() - songOffsetSec;

            if (t > viewEndSec)
                break;

            fn (t, k);
        }
    }

    void paint (juce::Graphics& g, juce::Rectangle<float> area, double viewStartSec, double viewEndSec) const
    {
        const double span = juce::jmax (0.01, viewEndSec - viewStartSec);

        forEachLine (viewStartSec, viewEndSec, area.getWidth(), [&] (double t, long long beat)
        {
            const float x = area.getX() + (float) ((t - viewStartSec) / span) * area.getWidth();
            const bool isBar = beat % beatsPerBar == 0;
            g.setColour (juce::Colours::white.withAlpha (isBar ? 0.11f : 0.04f));
            g.fillRect (x, area.getY(), 1.0f, area.getHeight());
        });
    }
};
