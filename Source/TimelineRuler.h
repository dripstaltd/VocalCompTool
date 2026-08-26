#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
class TimelineRuler : public juce::Component
{
public:
    TimelineRuler() = default;

    void setVisibleRange (double startSec, double endSec);
    void setPlayheadSeconds (double seconds);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    std::function<void(double /*seconds*/)> onSeek;
    std::function<void(double /*anchorSec*/, const juce::MouseEvent&, const juce::MouseWheelDetails&)> onWheel;

private:
    double viewStartSec = 0.0;
    double viewEndSec = 30.0;
    double playheadSec = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimelineRuler)
};
