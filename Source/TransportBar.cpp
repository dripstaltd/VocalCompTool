#include "TransportBar.h"

namespace
{
    constexpr int lcdTimeWidth = 166;
    constexpr int lcdCellWidth = 54;
    constexpr int lcdTempoWidth = 70;
}

TransportBar::TransportBar()
{
    homeButton.setTooltip ("Go to the start (Home)");
    rewindButton.setTooltip ("Back 5 seconds");
    previewButton.setTooltip ("Play / stop the comp (Space)");
    forwardButton.setTooltip ("Forward 5 seconds");
    endButton.setTooltip ("Go to the end of the comp");
    loopButton.setTooltip ("Loop the ruler selection, last swipe or whole song (L)");
    loopButton.setClickingTogglesState (true);

    for (auto* b : { &homeButton, &rewindButton, &previewButton, &forwardButton, &endButton, &loopButton })
        addAndMakeVisible (b);

    auto setUpSlider = [this] (juce::Slider& s, juce::Label& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setColour (juce::Label::textColourId, juce::Colour (MixcraftStyle::textDim));
        label.setFont (MixcraftStyle::font (12.0f));
        label.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (label);

        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        s.setWantsKeyboardFocus (false);
        addAndMakeVisible (s);
    };

    setUpSlider (crossfadeSlider, crossfadeLabel, "Crossfade");
    crossfadeSlider.setRange (0.0, 40.0, 1.0);
    crossfadeSlider.setValue (3.0);
    crossfadeSlider.setTextValueSuffix (" ms");

    setUpSlider (zoomSlider, zoomLabel, "Zoom");
    zoomSlider.setRange (0.25, 600.0, 0.01);
    zoomSlider.setSkewFactorFromMidPoint (20.0);
    zoomSlider.setValue (30.0);
    zoomSlider.setTextValueSuffix (" s");
}

void TransportBar::setDisplay (double seconds, double bpm, int beatsPerBar)
{
    if (seconds == displaySeconds && bpm == displayBpm && beatsPerBar == displayBeatsPerBar)
        return;

    displaySeconds = seconds;
    displayBpm = bpm;
    displayBeatsPerBar = beatsPerBar;
    repaint (getLcdBounds());
}

void TransportBar::setPlaying (bool isPlaying)
{
    previewButton.setIcon (isPlaying ? MixcraftStyle::Icon::stop : MixcraftStyle::Icon::play);
}

juce::Rectangle<int> TransportBar::getLcdBounds() const
{
    return { loopGroup.getRight() + 24, 10, lcdTimeWidth + lcdCellWidth + lcdTempoWidth, getHeight() - 20 };
}

juce::Rectangle<int> TransportBar::getTempoCellBounds() const
{
    return getLcdBounds().removeFromRight (lcdTempoWidth);
}

void TransportBar::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (MixcraftStyle::window));
    g.setColour (juce::Colour (MixcraftStyle::separator));
    g.fillRect (0, 0, getWidth(), 1);

    for (const auto& group : { playGroup, loopGroup })
    {
        g.setColour (juce::Colour (MixcraftStyle::control));
        g.fillRect (group);
    }

    // LCD: black panel, grey cell borders, blue digits
    auto lcd = getLcdBounds();
    g.setColour (juce::Colour (MixcraftStyle::lcd));
    g.fillRect (lcd);
    g.setColour (juce::Colour (MixcraftStyle::lcdBorder));
    g.drawRect (lcd, 1);

    auto timeCell = lcd.removeFromLeft (lcdTimeWidth);
    auto metreCell = lcd.removeFromLeft (lcdCellWidth);
    auto tempoCell = lcd;
    g.fillRect (metreCell.getX(), metreCell.getY(), 1, metreCell.getHeight());
    g.fillRect (tempoCell.getX(), tempoCell.getY(), 1, tempoCell.getHeight());

    const double t = juce::jmax (0.0, displaySeconds);
    const int minutes = (int) (t / 60.0);
    const auto timeText = juce::String::formatted ("%02d:%06.3f", minutes, t - minutes * 60.0);

    g.setColour (juce::Colour (MixcraftStyle::lcdText));
    g.setFont (juce::FontOptions ("Segoe UI Light", 26.0f, juce::Font::plain));
    g.drawText (timeText, timeCell.reduced (8, 0), juce::Justification::centredRight, false);

    g.setFont (MixcraftStyle::font (15.0f));
    g.drawText (juce::String (displayBeatsPerBar) + "/4", metreCell, juce::Justification::centred, false);
    g.drawText (displayBpm > 0.0 ? juce::String (displayBpm, 2) : juce::String ("--.--"), tempoCell,
                juce::Justification::centred, false);
}

void TransportBar::resized()
{
    auto area = getLocalBounds().reduced (0, 10);
    area.removeFromLeft (36);

    playGroup = area.removeFromLeft (5 * 34 + 8);
    auto play = playGroup.reduced (4, 4);

    for (auto* b : { &homeButton, &rewindButton, &previewButton, &forwardButton, &endButton })
        b->setBounds (play.removeFromLeft (34));

    area.removeFromLeft (12);
    loopGroup = area.removeFromLeft (34 + 8);
    loopButton.setBounds (loopGroup.reduced (4, 4));

    auto right = getLocalBounds().reduced (12, 16);
    right.removeFromLeft (getLcdBounds().getRight() + 12);

    const int sliderWidth = juce::jmin (170, right.getWidth() / 2 - 82);
    auto placeSlider = [&right, sliderWidth] (juce::Label& label, juce::Slider& slider)
    {
        label.setBounds (right.removeFromLeft (70));
        slider.setBounds (right.removeFromLeft (sliderWidth));
        right.removeFromLeft (12);
    };

    placeSlider (crossfadeLabel, crossfadeSlider);
    placeSlider (zoomLabel, zoomSlider);
}

void TransportBar::mouseUp (const juce::MouseEvent& e)
{
    if (getTempoCellBounds().contains (e.getPosition()) && onTempoClicked)
        onTempoClicked();
}
