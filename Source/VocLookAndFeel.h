#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
/** Flat, restrained LookAndFeel for Vocal Comp. */
class VocLookAndFeel : public juce::LookAndFeel_V4
{
public:
    static constexpr juce::uint32 bgDeep      = 0xff101214;
    static constexpr juce::uint32 bgPanel     = 0xff161a1f;
    static constexpr juce::uint32 bgSurface   = 0xff1e242c;
    static constexpr juce::uint32 bgButton    = 0xff2a313b;
    static constexpr juce::uint32 bgButtonHi  = 0xff343c48;
    static constexpr juce::uint32 accent      = 0xff3d9b8f;
    static constexpr juce::uint32 accentWarm  = 0xffc4783b;
    static constexpr juce::uint32 accentBlue  = 0xff4a6fa5;
    static constexpr juce::uint32 danger      = 0xff8a3d3d;
    static constexpr juce::uint32 textMuted   = 0xaaffffff;

    VocLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, juce::Colour (bgDeep));
        setColour (juce::TextButton::buttonColourId, juce::Colour (bgButton));
        setColour (juce::TextButton::buttonOnColourId, juce::Colour (accent));
        setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        setColour (juce::Slider::thumbColourId, juce::Colour (accent));
        setColour (juce::Slider::trackColourId, juce::Colour (accent).withAlpha (0.85f));
        setColour (juce::Slider::backgroundColourId, juce::Colour (0xff12161b));
        setColour (juce::Slider::textBoxTextColourId, juce::Colours::white.withAlpha (0.9f));
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (bgSurface));
        setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.88f));
        setColour (juce::ScrollBar::thumbColourId, juce::Colour (0xff3a4450));
        setColour (juce::ScrollBar::backgroundColourId, juce::Colour (bgDeep));
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (bgSurface));
        setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (accent).withAlpha (0.5f));
        setColour (juce::TextEditor::textColourId, juce::Colours::white);
        setColour (juce::CaretComponent::caretColourId, juce::Colour (accent));
    }

    void drawButtonBackground (juce::Graphics& g,
                               juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        auto base = backgroundColour;

        if (! button.isEnabled())
            base = base.withMultipliedAlpha (0.45f);
        else if (shouldDrawButtonAsDown)
            base = base.darker (0.12f);
        else if (shouldDrawButtonAsHighlighted)
            base = base.brighter (0.1f);

        g.setColour (base);
        g.fillRoundedRectangle (bounds, 5.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& button,
                         bool /*highlighted*/, bool /*down*/) override
    {
        auto colour = button.findColour (button.getToggleState() ? juce::TextButton::textColourOnId
                                                                 : juce::TextButton::textColourOffId);

        if (! button.isEnabled())
            colour = colour.withMultipliedAlpha (0.45f);

        g.setColour (colour);
        g.setFont (juce::FontOptions (12.5f, juce::Font::plain));
        g.drawText (button.getButtonText(),
                    button.getLocalBounds().reduced (6, 1),
                    juce::Justification::centred,
                    true);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                           const juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearHorizontal
            && style != juce::Slider::LinearBar
            && style != juce::Slider::LinearBarVertical)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos,
                                              0.0f, 0.0f, style, slider);
            return;
        }

        const auto track = juce::Rectangle<float> ((float) x,
                                                   (float) y + (float) height * 0.5f - 2.5f,
                                                   (float) width,
                                                   5.0f);

        g.setColour (slider.findColour (juce::Slider::backgroundColourId));
        g.fillRoundedRectangle (track, 2.5f);

        auto filled = track.withWidth (juce::jmax (5.0f, sliderPos - (float) x));
        g.setColour (slider.findColour (juce::Slider::trackColourId));
        g.fillRoundedRectangle (filled, 2.5f);

        g.setColour (slider.findColour (juce::Slider::thumbColourId));
        g.fillEllipse (sliderPos - 6.0f, track.getCentreY() - 6.0f, 12.0f, 12.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override
    {
        return juce::FontOptions (12.5f);
    }

    juce::Font getLabelFont (juce::Label&) override
    {
        return juce::FontOptions (12.0f);
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocLookAndFeel)
};
