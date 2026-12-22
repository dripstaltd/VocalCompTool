#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "GridPainter.h"

class VocalCompAudioProcessor;

//==============================================================================
/**
    Summary of the assembled comp: one coloured block per region.
    Drag a boundary to move the edit point, click a block to loop it,
    right-click to switch it to another take or delete it.
*/
class CompLaneComponent : public juce::Component
{
public:
    explicit CompLaneComponent (VocalCompAudioProcessor& processor);

    void setVisibleRange (double startSec, double endSec);
    void setPlayheadSeconds (double seconds);
    void setTempoGrid (const TempoGrid& grid);

    void paint (juce::Graphics& g) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    std::function<void(int64_t)> onSeek;
    std::function<void(int)> onLoopRegion;
    std::function<int64_t(int64_t)> snapSample;
    std::function<void(double, const juce::MouseEvent&, const juce::MouseWheelDetails&)> onWheel;

private:
    struct EdgeHit { int region = -1; bool startEdge = true; };

    juce::Rectangle<int> getWaveBounds() const;
    int64_t xToSample (float x) const;
    float sampleToX (int64_t sample) const;
    EdgeHit findEdge (float x) const;
    void showRegionMenu (int regionIndex);

    VocalCompAudioProcessor& processor;
    double viewStartSec = 0.0, viewEndSec = 30.0, playheadSec = 0.0;
    TempoGrid tempo;
    EdgeHit dragging;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompLaneComponent)
};
