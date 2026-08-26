#include "CompToolbar.h"
#include "VocLookAndFeel.h"

void CompToolbar::stylePrimary (juce::TextButton& b, juce::Colour fill)
{
    b.setColour (juce::TextButton::buttonColourId, fill);
    b.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
}

void CompToolbar::styleSecondary (juce::TextButton& b)
{
    b.setColour (juce::TextButton::buttonColourId, juce::Colour (VocLookAndFeel::bgButton));
    b.setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.92f));
}

CompToolbar::CompToolbar()
{
    stylePrimary (importButton, juce::Colour (VocLookAndFeel::accent));
    stylePrimary (saveMixcraftButton, juce::Colour (VocLookAndFeel::accentWarm));
    stylePrimary (previewButton, juce::Colour (VocLookAndFeel::accentBlue));

    styleSecondary (clearCompButton);
    styleSecondary (exportButton);
    styleSecondary (autoAlignButton);
    styleSecondary (resetOffsetsButton);

    autoAlignButton.setTooltip ("Align all takes to Take 1 using cross-correlation");
    resetOffsetsButton.setTooltip ("Clear every take offset back to 0");
    importButton.setTooltip ("Import WAV / AIFF / FLAC / MP3 takes");
    saveMixcraftButton.setTooltip ("Write the assembled comp back to Mixcraft");
    previewButton.setTooltip ("Preview the current comp");

    for (auto* b : { &importButton, &clearCompButton, &exportButton, &saveMixcraftButton,
                     &autoAlignButton, &resetOffsetsButton, &previewButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    crossfadeLabel.setText ("Crossfade", juce::dontSendNotification);
    crossfadeLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
    crossfadeLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (crossfadeLabel);

    crossfadeSlider.setRange (0.0, 40.0, 1.0);
    crossfadeSlider.setValue (3.0);
    crossfadeSlider.setTextValueSuffix (" ms");
    crossfadeSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
    crossfadeSlider.setColour (juce::Slider::thumbColourId, juce::Colour (VocLookAndFeel::accent));
    crossfadeSlider.setColour (juce::Slider::trackColourId, juce::Colour (VocLookAndFeel::accent).withAlpha (0.85f));
    addAndMakeVisible (crossfadeSlider);

    zoomLabel.setText ("Zoom", juce::dontSendNotification);
    zoomLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
    zoomLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (zoomLabel);

    zoomSlider.setRange (2.0, 120.0, 0.1);
    zoomSlider.setSkewFactorFromMidPoint (20.0);
    zoomSlider.setValue (30.0);
    zoomSlider.setTextValueSuffix (" s");
    zoomSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
    zoomSlider.setColour (juce::Slider::thumbColourId, juce::Colour (0xffd4b45a));
    zoomSlider.setColour (juce::Slider::trackColourId, juce::Colour (0xffd4b45a).withAlpha (0.75f));
    addAndMakeVisible (zoomSlider);

    statusLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.45f));
    statusLabel.setJustificationType (juce::Justification::centredRight);
    statusLabel.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (statusLabel);
}

void CompToolbar::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (VocLookAndFeel::bgPanel));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);

    g.setColour (juce::Colours::white.withAlpha (0.04f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 8.0f, 1.0f);
}

void CompToolbar::resized()
{
    auto area = getLocalBounds().reduced (10, 8);
    auto row1 = area.removeFromTop (28);
    area.removeFromTop (6);
    auto row2 = area.removeFromTop (28);

    const int gap = 6;
    auto place = [&gap] (juce::Rectangle<int>& row, juce::Component& c, int w)
    {
        c.setBounds (row.removeFromLeft (w));
        row.removeFromLeft (gap);
    };

    place (row1, importButton, 100);
    place (row1, clearCompButton, 88);
    place (row1, exportButton, 92);
    place (row1, saveMixcraftButton, 120);
    place (row1, previewButton, 78);
    statusLabel.setBounds (row1);

    place (row2, autoAlignButton, 96);
    place (row2, resetOffsetsButton, 104);
    place (row2, crossfadeLabel, 68);
    place (row2, crossfadeSlider, 150);
    place (row2, zoomLabel, 40);
    place (row2, zoomSlider, 150);
}
