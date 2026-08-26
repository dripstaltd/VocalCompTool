#include "CompToolbar.h"

CompToolbar::CompToolbar()
{
    auto style = [] (juce::TextButton& b, juce::Colour c)
    {
        b.setColour (juce::TextButton::buttonColourId, c);
        b.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    };

    style (importButton, juce::Colour (0xff2e7d6f));
    style (clearCompButton, juce::Colour (0xff4a4a4a));
    style (exportButton, juce::Colour (0xff3d5a80));
    style (saveMixcraftButton, juce::Colour (0xffb06a2b));
    style (autoAlignButton, juce::Colour (0xff4a6741));
    style (resetOffsetsButton, juce::Colour (0xff4a4a4a));
    style (previewButton, juce::Colour (0xff6b4f9a));

    autoAlignButton.setTooltip ("Align all takes to Take 1 using cross-correlation (optional)");
    resetOffsetsButton.setTooltip ("Clear every take offset back to 0");

    for (auto* b : { &importButton, &clearCompButton, &exportButton, &saveMixcraftButton,
                     &autoAlignButton, &resetOffsetsButton, &previewButton })
        addAndMakeVisible (b);

    crossfadeLabel.setText ("XFade ms", juce::dontSendNotification);
    crossfadeLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
    addAndMakeVisible (crossfadeLabel);

    crossfadeSlider.setRange (0.0, 40.0, 1.0);
    crossfadeSlider.setValue (3.0);
    crossfadeSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 36, 18);
    crossfadeSlider.setColour (juce::Slider::thumbColourId, juce::Colour (0xff4fc3f7));
    addAndMakeVisible (crossfadeSlider);

    zoomLabel.setText ("Zoom", juce::dontSendNotification);
    zoomLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
    addAndMakeVisible (zoomLabel);

    zoomSlider.setRange (2.0, 120.0, 0.1);
    zoomSlider.setSkewFactorFromMidPoint (20.0);
    zoomSlider.setValue (30.0);
    zoomSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 18);
    zoomSlider.setColour (juce::Slider::thumbColourId, juce::Colour (0xffffd54f));
    addAndMakeVisible (zoomSlider);

    statusLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.65f));
    statusLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (statusLabel);
}

void CompToolbar::resized()
{
    auto area = getLocalBounds().reduced (6, 4);
    auto row1 = area.removeFromTop (28);
    area.removeFromTop (2);
    auto row2 = area;

    const int gap = 4;
    auto place = [&gap] (juce::Rectangle<int>& row, juce::Component& c, int w)
    {
        c.setBounds (row.removeFromLeft (w));
        row.removeFromLeft (gap);
    };

    place (row1, importButton, 96);
    place (row1, clearCompButton, 88);
    place (row1, exportButton, 88);
    place (row1, saveMixcraftButton, 114);
    place (row1, previewButton, 80);
    statusLabel.setBounds (row1);

    place (row2, autoAlignButton, 96);
    place (row2, resetOffsetsButton, 104);
    place (row2, crossfadeLabel, 58);
    place (row2, crossfadeSlider, 110);
    place (row2, zoomLabel, 36);
    place (row2, zoomSlider, 120);
}

