#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
class CompToolbar : public juce::Component
{
public:
    CompToolbar();

    void paint (juce::Graphics& g) override;
    void resized() override;

    juce::TextButton importButton { "Import Takes" };
    juce::TextButton clearCompButton { "Clear Comp" };
    juce::TextButton exportButton { "Export WAV" };
    juce::TextButton saveMixcraftButton { "Save to Mixcraft" };
    juce::TextButton autoAlignButton { "Auto-Align" };
    juce::TextButton resetOffsetsButton { "Reset Offsets" };
    juce::TextButton previewButton { "Preview" };
    juce::Slider crossfadeSlider;
    juce::Label crossfadeLabel;
    juce::Label statusLabel;
    juce::Slider zoomSlider;
    juce::Label zoomLabel;

private:
    void stylePrimary (juce::TextButton& b, juce::Colour fill);
    void styleSecondary (juce::TextButton& b);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompToolbar)
};
