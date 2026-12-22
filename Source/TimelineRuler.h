#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "GridPainter.h"

//==============================================================================
class TimelineRuler : public juce::Component
{
public:
    TimelineRuler() = default;

    void setVisibleRange (double startSec, double endSec);
    void setPlayheadSeconds (double seconds);
    void setTempoGrid (const TempoGrid& grid);
    void setLoopRange (double startSec, double endSec, bool enabled);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    std::function<void(double /*seconds*/)> onSeek;
    /** Drag across the ruler to set a loop range (like a DAW cycle region). */
    std::function<void(double /*startSec*/, double /*endSec*/)> onLoopRangeDragged;
    std::function<void(double /*anchorSec*/, const juce::MouseEvent&, const juce::MouseWheelDetails&)> onWheel;
    /** Optional snapping for loop drags. */
    std::function<double(double)> snapSeconds;

private:
    double xToSeconds (float x) const;
    float secondsToX (double sec) const;

    double viewStartSec = 0.0;
    double viewEndSec = 30.0;
    double playheadSec = 0.0;
    TempoGrid tempo;

    double loopStartSec = 0.0, loopEndSec = 0.0;
    bool loopEnabled = false;

    bool draggingLoop = false;
    double dragStartSec = 0.0, dragEndSec = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimelineRuler)
};
