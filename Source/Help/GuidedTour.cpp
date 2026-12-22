#include "GuidedTour.h"
#include "../VocLookAndFeel.h"

namespace
{
    const juce::Colour highlightColour (0xffffd54f);
    constexpr int titleHeight = 26;
    constexpr int counterHeight = 18;
    constexpr int buttonRowHeight = 32;
}

//==============================================================================
GuidedTour::GuidedTour()
{
    setVisible (false);
    setWantsKeyboardFocus (true);
    setAlwaysOnTop (true);

    for (auto* b : { &backButton, &nextButton, &skipButton })
    {
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    nextButton.setColour (juce::TextButton::buttonColourId, juce::Colour (VocLookAndFeel::accent));
    skipButton.setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    skipButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.6f));

    backButton.onClick = [this] { showStep (current - 1); };
    nextButton.onClick = [this]
    {
        if (current + 1 >= (int) steps.size())
            finish();
        else
            showStep (current + 1);
    };
    skipButton.onClick = [this] { finish(); };
}

bool GuidedTour::isFirstRun (const juce::String& key)
{
    const auto marker = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                            .getChildFile ("BenjaAudio/Vocal Comp/help-" + key + ".seen");

    if (marker.existsAsFile())
        return false;

    marker.getParentDirectory().createDirectory();
    marker.create();
    return true;
}

void GuidedTour::setSteps (std::vector<Step> newSteps)
{
    steps = std::move (newSteps);
}

void GuidedTour::start (int stepIndex)
{
    if (steps.empty())
        return;

    if (auto* parent = getParentComponent())
        setBounds (parent->getLocalBounds());

    setVisible (true);
    toFront (true);
    startTimerHz (30);
    showStep (juce::jlimit (0, (int) steps.size() - 1, stepIndex));
    grabKeyboardFocus();
}

void GuidedTour::finish()
{
    stopTimer();
    setVisible (false);

    if (auto* parent = getParentComponent(); parent != nullptr && parent->getWantsKeyboardFocus() && parent->isShowing())
        parent->grabKeyboardFocus();

    if (onFinished)
        onFinished();
}

void GuidedTour::showStep (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) steps.size()))
        return;

    current = index;
    const bool last = current == (int) steps.size() - 1;
    backButton.setEnabled (current > 0);
    nextButton.setButtonText (last ? "Finish" : "Next");
    skipButton.setVisible (! last);

    layoutBubble();
    repaint();
}

void GuidedTour::resized()
{
    if (isVisible())
        layoutBubble();
}

juce::TextLayout GuidedTour::makeBodyLayout (float width) const
{
    juce::AttributedString text;
    text.setWordWrap (juce::AttributedString::byWord);
    text.setLineSpacing (3.0f);
    text.append (steps[(size_t) current].body, juce::Font (juce::FontOptions (15.0f)),
                 juce::Colours::white.withAlpha (0.9f));

    juce::TextLayout layout;
    layout.createLayout (text, width);
    return layout;
}

void GuidedTour::layoutBubble()
{
    if (steps.empty())
        return;

    const auto& step = steps[(size_t) current];
    auto* target = step.target != nullptr ? step.target() : nullptr;
    spotlight = {};

    if (target != nullptr && target->isShowing() && getParentComponent() != nullptr)
    {
        auto local = step.area != nullptr ? step.area (*target) : target->getLocalBounds();
        spotlight = getLocalArea (target, local).expanded (6).getIntersection (getLocalBounds().reduced (2));
    }

    const int width = juce::jmin (bubbleWidth, getWidth() - 24);
    const int textWidth = width - padding * 2;
    const int bodyHeight = (int) std::ceil (makeBodyLayout ((float) textWidth).getHeight());
    const int height = padding + counterHeight + titleHeight + 6 + bodyHeight + 16 + buttonRowHeight + padding;
    const auto bounds = getLocalBounds().reduced (12);
    constexpr int arrowGap = 16;

    if (spotlight.isEmpty())
    {
        bubble = juce::Rectangle<int> (width, height).withCentre (getLocalBounds().getCentre());
        arrowTip = {};
    }
    else
    {
        const bool fitsBelow = spotlight.getBottom() + arrowGap + height <= bounds.getBottom();
        const bool fitsAbove = spotlight.getY() - arrowGap - height >= bounds.getY();
        int y;

        if (fitsBelow || ! fitsAbove)
        {
            y = juce::jmin (spotlight.getBottom() + arrowGap, bounds.getBottom() - height);
            arrowFromTop = true;
        }
        else
        {
            y = spotlight.getY() - arrowGap - height;
            arrowFromTop = false;
        }

        const int x = juce::jlimit (bounds.getX(), juce::jmax (bounds.getX(), bounds.getRight() - width),
                                    spotlight.getCentreX() - width / 2);
        bubble = { x, y, width, height };

        // Arrow only when the bubble actually sits clear of the spotlight
        const bool clear = arrowFromTop ? bubble.getY() >= spotlight.getBottom() + 4
                                        : bubble.getBottom() <= spotlight.getY() - 4;
        arrowTip = clear ? juce::Point<float> ((float) juce::jlimit (bubble.getX() + 24, bubble.getRight() - 24,
                                                                     spotlight.getCentreX()),
                                               (float) (arrowFromTop ? spotlight.getBottom() + 2
                                                                     : spotlight.getY() - 2))
                         : juce::Point<float>();
    }

    auto buttons = bubble.reduced (padding).removeFromBottom (buttonRowHeight);
    nextButton.setBounds (buttons.removeFromRight (90));
    buttons.removeFromRight (8);
    backButton.setBounds (buttons.removeFromRight (80));
    skipButton.setBounds (buttons.removeFromLeft (90));
}

void GuidedTour::paint (juce::Graphics& g)
{
    if (steps.empty())
        return;

    // Dim everything except the spotlight
    juce::Path shade;
    shade.addRectangle (getLocalBounds().toFloat());

    if (! spotlight.isEmpty())
    {
        shade.addRoundedRectangle (spotlight.toFloat(), 8.0f);
        shade.setUsingNonZeroWinding (false);
    }

    g.setColour (juce::Colours::black.withAlpha (0.68f));
    g.fillPath (shade);

    if (! spotlight.isEmpty())
    {
        const float glow = 0.5f + 0.5f * std::sin (pulse);
        g.setColour (highlightColour.withAlpha (0.35f + 0.5f * glow));
        g.drawRoundedRectangle (spotlight.toFloat().expanded (1.0f + 2.0f * glow), 9.0f, 2.5f);
    }

    // Speech bubble
    const auto b = bubble.toFloat();
    juce::Path shape;
    shape.addRoundedRectangle (b, 10.0f);

    if (arrowTip != juce::Point<float>())
    {
        const float baseY = arrowFromTop ? b.getY() + 1.0f : b.getBottom() - 1.0f;
        juce::Path arrow;
        arrow.addTriangle (arrowTip.x - 11.0f, baseY, arrowTip.x + 11.0f, baseY, arrowTip.x, arrowTip.y + (arrowFromTop ? 4.0f : -4.0f));
        shape.addPath (arrow);
    }

    g.setColour (juce::Colour (VocLookAndFeel::bgSurface));
    g.fillPath (shape);
    g.setColour (highlightColour.withAlpha (0.7f));
    g.strokePath (shape, juce::PathStrokeType (1.5f));

    auto content = bubble.reduced (padding);

    g.setColour (highlightColour);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("STEP " + juce::String (current + 1) + " OF " + juce::String (steps.size()),
                content.removeFromTop (counterHeight), juce::Justification::centredLeft);

    // Progress dots
    {
        const int n = (int) steps.size();
        const float dot = 6.0f, gap = 4.0f;
        float x = (float) content.getRight() - n * (dot + gap);

        for (int i = 0; i < n; ++i, x += dot + gap)
        {
            g.setColour (i == current ? highlightColour : juce::Colours::white.withAlpha (i < current ? 0.5f : 0.15f));
            g.fillEllipse (x, (float) content.getY() - counterHeight + 6.0f, dot, dot);
        }
    }

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    g.drawText (steps[(size_t) current].title, content.removeFromTop (titleHeight), juce::Justification::centredLeft, true);
    content.removeFromTop (6);

    makeBodyLayout ((float) content.getWidth()).draw (g, content.toFloat());
}

bool GuidedTour::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
        finish();
    else if (key == juce::KeyPress::rightKey || key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey)
        nextButton.triggerClick();
    else if (key == juce::KeyPress::leftKey && current > 0)
        showStep (current - 1);

    return true; // keep keys away from the editor while the tour is up
}

void GuidedTour::timerCallback()
{
    pulse += 0.18f;

    if (! spotlight.isEmpty())
        repaint (spotlight.expanded (6));
}
