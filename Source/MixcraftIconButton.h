#pragma once

#include "MixcraftStyle.h"

//==============================================================================
/** White vector icon on a flat background, like Mixcraft's toolbar and transport buttons. */
class MixcraftIconButton : public juce::Button
{
public:
    MixcraftIconButton (MixcraftStyle::Icon iconToUse, juce::Colour backgroundColour)
        : juce::Button ({}), icon (iconToUse), background (backgroundColour)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    void setIcon (MixcraftStyle::Icon newIcon)
    {
        if (icon != newIcon)
        {
            icon = newIcon;
            repaint();
        }
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        auto bg = getToggleState() ? juce::Colour (MixcraftStyle::active) : background;

        if (down)
            bg = bg.darker (0.2f);
        else if (highlighted)
            bg = bg.brighter (0.15f);

        g.setColour (bg);
        g.fillRect (getLocalBounds());

        const auto ink = isEnabled() ? juce::Colours::white : juce::Colours::white.withAlpha (0.3f);
        const auto size = (float) juce::jmin (getWidth(), getHeight()) * 0.62f;
        MixcraftStyle::paintIcon (g, icon, getLocalBounds().toFloat().withSizeKeepingCentre (size, size), ink);
    }

private:
    MixcraftStyle::Icon icon;
    juce::Colour background;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixcraftIconButton)
};
