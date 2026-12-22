#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "MixcraftIconButton.h"

//==============================================================================
/** The top toolbar row, laid out like Mixcraft's: icon buttons, then flat text buttons. */
class CompToolbar : public juce::Component
{
public:
    CompToolbar();

    void paint (juce::Graphics& g) override;
    void resized() override;

    /** Space on the right that the editor fills (Guide / Learn), left of the logo. */
    static constexpr int rightReserved = 330;
    static constexpr int logoWidth = 170;

    MixcraftIconButton importButton { MixcraftStyle::Icon::folder, juce::Colour (MixcraftStyle::toolbar) };
    MixcraftIconButton exportButton { MixcraftStyle::Icon::save, juce::Colour (MixcraftStyle::toolbar) };
    MixcraftIconButton undoButton { MixcraftStyle::Icon::undo, juce::Colour (MixcraftStyle::toolbar) };
    MixcraftIconButton redoButton { MixcraftStyle::Icon::redo, juce::Colour (MixcraftStyle::toolbar) };
    juce::TextButton projectButton { "Open MX9" };
    juce::TextButton snapButton { "Snap Off" };
    juce::TextButton clearCompButton { "Clear Comp" };
    juce::TextButton autoAlignButton { "Auto-Align" };
    juce::TextButton resetOffsetsButton { "Reset Offsets" };
    juce::TextButton saveDawButton { "Save to DAW" };

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompToolbar)
};
