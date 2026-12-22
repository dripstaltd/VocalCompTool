#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "MixcraftStyle.h"

//==============================================================================
/** Mixcraft 9 dark theme: flat grey controls, blue when active, Segoe UI. */
class VocLookAndFeel : public juce::LookAndFeel_V4
{
public:
    static constexpr juce::uint32 bgDeep      = MixcraftStyle::window;
    static constexpr juce::uint32 bgPanel     = MixcraftStyle::window;
    static constexpr juce::uint32 bgSurface   = MixcraftStyle::lane;
    static constexpr juce::uint32 bgButton    = MixcraftStyle::control;
    static constexpr juce::uint32 bgButtonHi  = MixcraftStyle::controlHi;
    static constexpr juce::uint32 accent      = MixcraftStyle::active;
    static constexpr juce::uint32 accentWarm  = MixcraftStyle::active;
    static constexpr juce::uint32 accentBlue  = MixcraftStyle::active;
    static constexpr juce::uint32 danger      = MixcraftStyle::record;
    static constexpr juce::uint32 textMuted   = 0xaaffffff;

    VocLookAndFeel()
    {
        setDefaultSansSerifTypefaceName ("Segoe UI");

        setColour (juce::ResizableWindow::backgroundColourId, juce::Colour (bgDeep));
        setColour (juce::DocumentWindow::textColourId, juce::Colours::white);
        setColour (juce::TextButton::buttonColourId, juce::Colour (bgButton));
        setColour (juce::TextButton::buttonOnColourId, juce::Colour (accent));
        setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        setColour (juce::Slider::thumbColourId, juce::Colour (0xffd0d0d0));
        setColour (juce::Slider::trackColourId, juce::Colour (accent));
        setColour (juce::Slider::backgroundColourId, juce::Colour (MixcraftStyle::lcd));
        setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (MixcraftStyle::lcdBorder));
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (MixcraftStyle::lcd));
        setColour (juce::Label::textColourId, juce::Colours::white);
        setColour (juce::ScrollBar::thumbColourId, juce::Colour (bgButtonHi));
        setColour (juce::ScrollBar::backgroundColourId, juce::Colour (MixcraftStyle::headerDark));
        setColour (juce::TextEditor::backgroundColourId, juce::Colour (MixcraftStyle::lcd));
        setColour (juce::TextEditor::outlineColourId, juce::Colour (MixcraftStyle::lcdBorder));
        setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (accent));
        setColour (juce::TextEditor::textColourId, juce::Colours::white);
        setColour (juce::CaretComponent::caretColourId, juce::Colours::white);
        setColour (juce::AlertWindow::backgroundColourId, juce::Colour (bgDeep));
        setColour (juce::AlertWindow::textColourId, juce::Colours::white);
        setColour (juce::AlertWindow::outlineColourId, juce::Colour (bgButton));
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (bgDeep));
        setColour (juce::PopupMenu::textColourId, juce::Colours::white);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (accent));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xfff0f0f0));
        setColour (juce::TooltipWindow::textColourId, juce::Colours::black);
        setColour (juce::TooltipWindow::outlineColourId, juce::Colour (0xff767676));
    }

    void drawButtonBackground (juce::Graphics& g,
                               juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
    {
        auto base = button.getToggleState() ? button.findColour (juce::TextButton::buttonOnColourId)
                                            : backgroundColour;

        if (! button.isEnabled())
            base = base.withMultipliedAlpha (0.5f);
        else if (shouldDrawButtonAsDown)
            base = base.darker (0.2f);
        else if (shouldDrawButtonAsHighlighted)
            base = base.brighter (0.15f);

        g.setColour (base);
        g.fillRect (button.getLocalBounds());
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& button,
                         bool /*highlighted*/, bool /*down*/) override
    {
        auto colour = button.findColour (button.getToggleState() ? juce::TextButton::textColourOnId
                                                                 : juce::TextButton::textColourOffId);

        if (! button.isEnabled())
            colour = colour.withMultipliedAlpha (0.4f);

        g.setColour (colour);
        g.setFont (MixcraftStyle::font (13.0f));
        g.drawText (button.getButtonText(), button.getLocalBounds().reduced (4, 0),
                    juce::Justification::centred, true);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                           const juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearHorizontal)
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, 0.0f, 0.0f, style, slider);
            return;
        }

        // Mixcraft fader: a dark recessed groove with a grey cap
        const auto groove = juce::Rectangle<float> ((float) x, (float) y + (float) height * 0.5f - 2.0f, (float) width, 4.0f);
        g.setColour (slider.findColour (juce::Slider::backgroundColourId));
        g.fillRect (groove);
        g.setColour (juce::Colour (MixcraftStyle::lcdBorder));
        g.drawRect (groove, 1.0f);

        g.setColour (slider.findColour (juce::Slider::trackColourId));
        g.fillRect (groove.withWidth (juce::jmax (0.0f, sliderPos - (float) x)).reduced (0.0f, 1.0f));

        const auto cap = juce::Rectangle<float> (7.0f, juce::jmin ((float) height, 14.0f))
                             .withCentre ({ sliderPos, groove.getCentreY() });
        g.setColour (slider.findColour (juce::Slider::thumbColourId));
        g.fillRect (cap);
        g.setColour (juce::Colours::black);
        g.fillRect (cap.withSizeKeepingCentre (1.0f, cap.getHeight() - 4.0f));
    }

    void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int width, int height,
                        bool isVertical, int thumbStart, int thumbSize, bool isMouseOver, bool isMouseDown) override
    {
        g.setColour (juce::Colour (MixcraftStyle::headerDark));
        g.fillRect (x, y, width, height);

        const auto thumb = isVertical ? juce::Rectangle<int> (x + 2, thumbStart, width - 4, thumbSize)
                                      : juce::Rectangle<int> (thumbStart, y + 2, thumbSize, height - 4);
        g.setColour (juce::Colour (isMouseDown ? 0xff6a6b6b : isMouseOver ? MixcraftStyle::controlHi : MixcraftStyle::control));
        g.fillRect (thumb);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override   { return MixcraftStyle::font (13.0f); }
    juce::Font getLabelFont (juce::Label&) override                  { return MixcraftStyle::font (13.0f); }
    juce::Font getPopupMenuFont() override                           { return MixcraftStyle::font (14.0f); }
    juce::Font getAlertWindowMessageFont() override                  { return MixcraftStyle::font (14.0f); }
    juce::Font getAlertWindowTitleFont() override                    { return MixcraftStyle::font (16.0f, true); }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override
    {
        g.fillAll (findColour (juce::TooltipWindow::backgroundColourId));
        g.setColour (findColour (juce::TooltipWindow::outlineColourId));
        g.drawRect (0, 0, width, height);
        g.setColour (findColour (juce::TooltipWindow::textColourId));
        g.setFont (MixcraftStyle::font (13.0f));
        g.drawFittedText (text, juce::Rectangle<int> (width, height).reduced (6, 2), juce::Justification::centredLeft, 4);
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocLookAndFeel)
};
