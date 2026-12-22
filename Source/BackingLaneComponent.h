#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "GridPainter.h"
#include "LaneIconButton.h"

class VocalCompAudioProcessor;

//==============================================================================
/**
    Backing / reference mix lane. Plays under the takes during preview so
    phrasing can be judged in time; never included in the exported comp.
*/
class BackingLaneComponent : public juce::Component,
                             private juce::ChangeListener
{
public:
    explicit BackingLaneComponent (VocalCompAudioProcessor& processor);
    ~BackingLaneComponent() override;

    void setVisibleRange (double startSec, double endSec);
    void setPlayheadSeconds (double seconds);
    void setTempoGrid (const TempoGrid& grid);
    /** Re-read backing file / gain / song offset from the engine. */
    void refresh();

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    std::function<void(double)> onSeek;
    std::function<void()> onLoadClicked;
    std::function<void()> onSetPositionClicked;
    std::function<void(double, const juce::MouseEvent&, const juce::MouseWheelDetails&)> onWheel;

    static constexpr int laneHeight = 62;

    /** For the guided tour to point at. */
    juce::Component& getSetButton() noexcept      { return setButton; }
    juce::Component& getNudgeButton() noexcept    { return nudgeLeftButton; }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    juce::Rectangle<int> getWaveBounds() const;
    juce::Rectangle<int> getControlStripBounds() const;

    VocalCompAudioProcessor& processor;
    std::unique_ptr<juce::AudioThumbnail> thumbnail;
    juce::File thumbnailFile;
    juce::ValueTree arrangement;

    juce::Label titleLabel;
    juce::TextButton muteButton { "mute" };
    LaneIconButton removeButton { LaneIconButton::Icon::Delete, juce::Colour (0xff414242) };
    juce::TextButton nudgeLeftButton { "-10" }, nudgeRightButton { "+10" }, setButton { "Set..." };
    juce::Slider gainSlider;

    double viewStartSec = 0.0, viewEndSec = 30.0, playheadSec = 0.0;
    TempoGrid tempo;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BackingLaneComponent)
};
