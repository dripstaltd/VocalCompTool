#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CompEngine.h"
#include "LaneIconButton.h"

class VocalCompAudioProcessor;

//==============================================================================
/** One take lane: waveform + swipe-to-select + optional offset nudges. */
class TakeLaneComponent : public juce::Component,
                          private juce::ChangeListener
{
public:
    TakeLaneComponent (VocalCompAudioProcessor& processor, int takeIndex);
    ~TakeLaneComponent() override;

    void setTakeIndex (int index) noexcept { takeIndex = index; }
    int getTakeIndex() const noexcept { return takeIndex; }

    void setVisibleRange (double startSec, double endSec);
    void setPlayheadSeconds (double seconds);
    void refreshOffsetLabel();

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    std::function<void()> onMuteToggled;
    std::function<void()> onColourClicked;
    std::function<void()> onDeleteClicked;
    std::function<void(double /*anchorSec*/, const juce::MouseEvent&, const juce::MouseWheelDetails&)> onWheel;

    static constexpr int gutterWidth = 220;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuildThumbnail();
    int64_t xToSample (float x) const;
    float sampleToX (int64_t sample) const;
    juce::Rectangle<int> getWaveBounds() const;
    int64_t getTakeOffsetSamples() const;

    VocalCompAudioProcessor& processor;
    int takeIndex = 0;

    std::unique_ptr<juce::AudioThumbnail> thumbnail;
    LaneIconButton muteButton { LaneIconButton::Icon::Mute, juce::Colour (0xff2a313b) };
    juce::TextButton colourButton;
    LaneIconButton deleteButton { LaneIconButton::Icon::Delete, juce::Colour (0xff8a3d3d) };
    juce::TextButton nudgeLeftButton { "-10" };
    juce::TextButton nudgeRightButton { "+10" };
    juce::TextButton resetOffsetButton { "0" };
    juce::Label nameLabel;
    juce::Label offsetLabel;

    double viewStartSec = 0.0;
    double viewEndSec = 30.0;
    double playheadSec = 0.0;

    bool swiping = false;
    int64_t swipeStart = 0;
    int64_t swipeEnd = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TakeLaneComponent)
};
