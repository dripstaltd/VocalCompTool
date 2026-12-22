#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "MixcraftIconButton.h"

//==============================================================================
/** Mixcraft-style transport: grouped play controls, the blue LCD, crossfade and zoom. */
class TransportBar : public juce::Component
{
public:
    TransportBar();

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent& e) override;

    /** Update the LCD; bpm <= 0 shows dashes. */
    void setDisplay (double seconds, double bpm, int beatsPerBar);
    void setPlaying (bool isPlaying);

    std::function<void()> onTempoClicked;

    MixcraftIconButton homeButton { MixcraftStyle::Icon::home, juce::Colour (MixcraftStyle::control) };
    MixcraftIconButton rewindButton { MixcraftStyle::Icon::rewind, juce::Colour (MixcraftStyle::control) };
    MixcraftIconButton previewButton { MixcraftStyle::Icon::play, juce::Colour (MixcraftStyle::control) };
    MixcraftIconButton forwardButton { MixcraftStyle::Icon::fastForward, juce::Colour (MixcraftStyle::control) };
    MixcraftIconButton endButton { MixcraftStyle::Icon::end, juce::Colour (MixcraftStyle::control) };
    MixcraftIconButton loopButton { MixcraftStyle::Icon::loop, juce::Colour (MixcraftStyle::control) };

    juce::Slider crossfadeSlider;
    juce::Label crossfadeLabel;
    juce::Slider zoomSlider;
    juce::Label zoomLabel;

private:
    juce::Rectangle<int> getLcdBounds() const;
    juce::Rectangle<int> getTempoCellBounds() const;

    double displaySeconds = 0.0, displayBpm = 0.0;
    int displayBeatsPerBar = 4;
    juce::Rectangle<int> playGroup, loopGroup;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TransportBar)
};
