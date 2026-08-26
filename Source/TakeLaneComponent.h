#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "CompEngine.h"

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

    std::function<void()> onMuteToggled;
    std::function<void()> onColourClicked;
    std::function<void()> onDeleteClicked;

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
    juce::TextButton muteButton { "M" };
    juce::TextButton colourButton;
    juce::TextButton deleteButton { "×" };
    juce::TextButton nudgeLeftButton { "-10ms" };
    juce::TextButton nudgeRightButton { "+10ms" };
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
