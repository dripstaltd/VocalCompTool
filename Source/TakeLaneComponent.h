#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CompEngine.h"
#include "GridPainter.h"
#include "LaneIconButton.h"

class VocalCompAudioProcessor;

//==============================================================================
/** One take lane, drawn as a Mixcraft track: header on the left, the take as a clip, swipe to comp. */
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
    void setTempoGrid (const TempoGrid& grid);
    void refreshOffsetLabel();
    /** Re-read name / colour / mute / audition state after an engine change. */
    void refresh();

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override;

    std::function<void()> onMuteToggled;
    std::function<void()> onColourClicked;
    std::function<void()> onDeleteClicked;
    std::function<void()> onAuditionToggled;
    /** Called after a swipe with the selected range (used as the loop range). */
    std::function<void(int64_t)> onSeek;
    std::function<void(int64_t, int64_t)> onSwiped;
    std::function<int64_t(int64_t)> snapSample;
    std::function<void(double /*anchorSec*/, const juce::MouseEvent&, const juce::MouseWheelDetails&)> onWheel;

    static constexpr int gutterWidth = 220;
    static constexpr int laneHeight = 62;

    /** For the guided tour to point at. */
    juce::Component& getMuteButton() noexcept     { return muteButton; }
    juce::Component& getSoloButton() noexcept     { return soloButton; }
    juce::Component& getNudgeButton() noexcept    { return nudgeLeftButton; }
    juce::Rectangle<int> getWaveArea() const      { return getWaveBounds(); }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuildThumbnail();
    int64_t xToSample (float x) const;
    float sampleToX (int64_t sample) const;
    juce::Rectangle<int> getWaveBounds() const;
    juce::Rectangle<int> getControlStripBounds() const;
    int64_t getTakeOffsetSamples() const;

    VocalCompAudioProcessor& processor;
    int takeIndex = 0;

    std::unique_ptr<juce::AudioThumbnail> thumbnail;
    juce::TextButton muteButton { "mute" };
    juce::TextButton colourButton;
    LaneIconButton deleteButton { LaneIconButton::Icon::Delete, juce::Colour (0xff414242) };
    juce::TextButton soloButton { "solo" };
    juce::TextButton nudgeLeftButton { "-10" };
    juce::TextButton nudgeRightButton { "+10" };
    juce::TextButton resetOffsetButton { "0" };
    juce::Label nameLabel;
    juce::Label offsetLabel;

    double viewStartSec = 0.0;
    double viewEndSec = 30.0;
    double playheadSec = 0.0;
    TempoGrid tempo;

    bool swiping = false;
    int64_t swipeStart = 0;
    int64_t swipeEnd = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TakeLaneComponent)
};
