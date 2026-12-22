#include "CompToolbar.h"

CompToolbar::CompToolbar()
{
    projectButton.setTooltip ("Open the saved Mixcraft project and choose a vocal track and backing");
    addChildComponent (projectButton);
    importButton.setTooltip ("Import WAV / AIFF / FLAC / MP3 takes");
    exportButton.setTooltip ("Export the comp as a WAV, padded to song start");
    undoButton.setTooltip ("Undo (Ctrl+Z)");
    redoButton.setTooltip ("Redo (Ctrl+Y)");
    snapButton.setTooltip ("Snap swipes and edges to beats (needs a tempo; hold Alt to bypass)");
    clearCompButton.setTooltip ("Remove every comp region");
    autoAlignButton.setTooltip ("Align all takes to Take 1 using cross-correlation");
    resetOffsetsButton.setTooltip ("Clear every take offset back to 0");
    saveDawButton.setTooltip ("Send the assembled comp back to the DAW");

    snapButton.setClickingTogglesState (true);
    snapButton.onStateChange = [this]
    {
        snapButton.setButtonText (snapButton.getToggleState() ? "Snap On" : "Snap Off");
    };

    saveDawButton.setColour (juce::TextButton::buttonColourId, juce::Colour (MixcraftStyle::active));

    for (auto* b : std::initializer_list<juce::Button*> { &importButton, &exportButton, &undoButton, &redoButton,
                                                          &snapButton, &clearCompButton, &autoAlignButton,
                                                          &resetOffsetsButton, &saveDawButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (b);
    }
}

void CompToolbar::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (MixcraftStyle::toolbar));

    // Separators between button groups
    g.setColour (juce::Colour (MixcraftStyle::control));

    for (auto* after : { (juce::Component*) &exportButton, (juce::Component*) &redoButton })
        g.fillRect (after->getRight() + 4, 7, 1, getHeight() - 14);

    // Wordmark in the spot where Mixcraft shows its logo
    auto logo = getLocalBounds().removeFromRight (logoWidth).reduced (10, 0).toFloat();
    const auto font = juce::Font (juce::FontOptions ("Segoe UI", 21.0f, juce::Font::bold | juce::Font::italic));
    g.setFont (font);

    juce::GlyphArrangement vocal;
    vocal.addLineOfText (font, "VOCAL", 0.0f, 0.0f);
    const float vocalWidth = vocal.getBoundingBox (0, -1, true).getWidth();

    g.setColour (juce::Colours::white);
    g.drawText ("VOCAL", logo.withWidth (vocalWidth + 2.0f), juce::Justification::centredLeft, false);
    g.setColour (juce::Colour (0xff7ac143));
    g.drawText ("COMP", logo.withTrimmedLeft (vocalWidth + 4.0f), juce::Justification::centredLeft, false);
}

void CompToolbar::resized()
{
    auto row = getLocalBounds().reduced (6, 4);
    row.removeFromRight (rightReserved);

    auto place = [&row] (juce::Component& c, int w, int gapAfter)
    {
        c.setBounds (row.removeFromLeft (w));
        row.removeFromLeft (gapAfter);
    };

    if (projectButton.isVisible())
        place (projectButton, 92, 6);
    place (importButton, 28, 2);
    place (exportButton, 28, 10);
    place (undoButton, 28, 2);
    place (redoButton, 28, 12);
    place (snapButton, 92, 6);
    place (clearCompButton, 92, 6);
    place (autoAlignButton, 92, 6);
    place (resetOffsetsButton, 104, 6);
    place (saveDawButton, 104, 0);
}
