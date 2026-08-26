#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
/** Small toolbar control that draws vector icons (avoids missing Unicode glyphs). */
class LaneIconButton : public juce::Button
{
public:
    enum class Icon
    {
        Mute,
        Muted,
        Delete
    };

    LaneIconButton (Icon iconToUse, juce::Colour backgroundColour)
        : juce::Button ({}),
          icon (iconToUse),
          background (backgroundColour)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setIcon (Icon newIcon)
    {
        if (icon == newIcon)
            return;

        icon = newIcon;
        repaint();
    }

    void setBackgroundColour (juce::Colour c)
    {
        if (background == c)
            return;

        background = c;
        repaint();
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        auto bounds = getLocalBounds().toFloat().reduced (0.5f);
        auto bg = background;

        if (down)
            bg = bg.darker (0.12f);
        else if (highlighted)
            bg = bg.brighter (0.1f);

        g.setColour (bg);
        g.fillRoundedRectangle (bounds, 4.0f);

        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

        g.setColour (juce::Colours::white.withAlpha (0.92f));
        drawIcon (g, bounds.reduced (5.5f), icon);
    }

private:
    static void drawIcon (juce::Graphics& g, juce::Rectangle<float> r, Icon kind)
    {
        switch (kind)
        {
            case Icon::Delete:
            {
                const float inset = r.getWidth() * 0.18f;
                auto x = r.reduced (inset);
                g.drawLine (x.getX(), x.getY(), x.getRight(), x.getBottom(), 1.8f);
                g.drawLine (x.getRight(), x.getY(), x.getX(), x.getBottom(), 1.8f);
                break;
            }

            case Icon::Mute:
            case Icon::Muted:
            {
                const bool muted = (kind == Icon::Muted);
                const float midY = r.getCentreY();

                juce::Path cone;
                cone.startNewSubPath (r.getX(), midY - r.getHeight() * 0.16f);
                cone.lineTo (r.getX() + r.getWidth() * 0.26f, midY - r.getHeight() * 0.16f);
                cone.lineTo (r.getX() + r.getWidth() * 0.52f, r.getY() + 1.0f);
                cone.lineTo (r.getX() + r.getWidth() * 0.52f, r.getBottom() - 1.0f);
                cone.lineTo (r.getX() + r.getWidth() * 0.26f, midY + r.getHeight() * 0.16f);
                cone.lineTo (r.getX(), midY + r.getHeight() * 0.16f);
                cone.closeSubPath();
                g.fillPath (cone);

                if (muted)
                {
                    g.drawLine (r.getX() + 1.0f, r.getBottom() - 1.0f,
                                r.getRight() - 1.0f, r.getY() + 1.0f, 1.8f);
                }
                else
                {
                    juce::Path arc;
                    const float cx = r.getX() + r.getWidth() * 0.58f;
                    arc.addCentredArc (cx, midY,
                                       r.getWidth() * 0.22f, r.getHeight() * 0.28f,
                                       0.0f,
                                       -juce::MathConstants<float>::halfPi * 0.85f,
                                       juce::MathConstants<float>::halfPi * 0.85f,
                                       true);
                    g.strokePath (arc, juce::PathStrokeType (1.5f));
                }
                break;
            }
        }
    }

    Icon icon;
    juce::Colour background;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LaneIconButton)
};
