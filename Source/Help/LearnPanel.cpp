#include "LearnPanel.h"
#include "../VocLookAndFeel.h"

namespace
{
    const juce::Colour highlightColour (0xffffd54f);
    constexpr int listWidth = 230;

    juce::TextLayout makeLayout (const juce::String& text, float size, bool bold, juce::Colour colour, float width)
    {
        juce::AttributedString s;
        s.setWordWrap (juce::AttributedString::byWord);
        s.setLineSpacing (4.0f);
        s.append (text, juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)), colour);

        juce::TextLayout layout;
        layout.createLayout (s, juce::jmax (10.0f, width));
        return layout;
    }
}

//==============================================================================
/** Scrollable body of one lesson: title, intro, numbered step cards, tip. */
class LearnPanel::LessonView : public juce::Component
{
public:
    void setLesson (const Lesson* l, int width)
    {
        lesson = l;
        setSize (width, measure (width));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (lesson != nullptr)
            draw (&g, getWidth());
    }

private:
    int measure (int width) { return lesson != nullptr ? draw (nullptr, width) : 0; }

    /** Lays out (and draws when g != nullptr); returns the total height. */
    int draw (juce::Graphics* g, int width)
    {
        const float w = (float) width;
        float y = 4.0f;

        auto block = [&] (const juce::TextLayout& layout, float x, float blockWidth)
        {
            if (g != nullptr)
                layout.draw (*g, { x, y, blockWidth, layout.getHeight() });
            y += layout.getHeight();
        };

        block (makeLayout (lesson->title, 26.0f, true, juce::Colours::white, w), 0.0f, w);
        y += 10.0f;
        block (makeLayout (lesson->intro, 17.0f, false, juce::Colours::white.withAlpha (0.85f), w), 0.0f, w);
        y += 18.0f;

        for (int i = 0; i < lesson->steps.size(); ++i)
        {
            constexpr float circle = 30.0f, inset = 14.0f;
            const float textX = inset + circle + 14.0f;
            const auto layout = makeLayout (lesson->steps[i], 16.0f, false, juce::Colours::white.withAlpha (0.92f),
                                            w - textX - inset);
            const float cardH = juce::jmax (circle, layout.getHeight()) + inset * 2.0f;

            if (g != nullptr)
            {
                const juce::Rectangle<float> card (0.0f, y, w, cardH);
                g->setColour (juce::Colour (VocLookAndFeel::bgSurface));
                g->fillRoundedRectangle (card, 10.0f);

                const juce::Rectangle<float> num (inset, y + inset, circle, circle);
                g->setColour (juce::Colour (VocLookAndFeel::accent));
                g->fillEllipse (num);
                g->setColour (juce::Colours::white);
                g->setFont (juce::FontOptions (16.0f, juce::Font::bold));
                g->drawText (juce::String (i + 1), num, juce::Justification::centred);

                layout.draw (*g, { textX, y + inset + juce::jmax (0.0f, (circle - layout.getHeight()) * 0.5f),
                                   w - textX - inset, layout.getHeight() });
            }

            y += cardH + 10.0f;
        }

        if (lesson->tip.isNotEmpty())
        {
            y += 6.0f;
            constexpr float inset = 14.0f;
            const auto layout = makeLayout ("Tip:  " + lesson->tip, 15.0f, false, juce::Colour (0xff1a1a1a), w - inset * 2.0f);
            const float h = layout.getHeight() + inset * 2.0f;

            if (g != nullptr)
            {
                g->setColour (highlightColour.withAlpha (0.9f));
                g->fillRoundedRectangle (0.0f, y, w, h, 10.0f);
                layout.draw (*g, { inset, y + inset, w - inset * 2.0f, layout.getHeight() });
            }

            y += h;
        }

        return (int) std::ceil (y + 12.0f);
    }

    const Lesson* lesson = nullptr;
};

//==============================================================================
LearnPanel::LearnPanel() : lessonView (std::make_unique<LessonView>())
{
    setVisible (false);
    setWantsKeyboardFocus (true);
    setAlwaysOnTop (true);

    viewport.setViewedComponent (lessonView.get(), false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);

    for (auto* b : { &showMeButton, &tourButton, &prevButton, &nextButton, &closeButton })
    {
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    showMeButton.setColour (juce::TextButton::buttonColourId, juce::Colour (VocLookAndFeel::accent));
    tourButton.setColour (juce::TextButton::buttonColourId, juce::Colour (VocLookAndFeel::accentBlue));

    showMeButton.onClick = [this]
    {
        const int step = lessons[(size_t) selected].tourStep;
        close();

        if (onShowMe)
            onShowMe (step);
    };

    tourButton.onClick = [this]
    {
        close();

        if (onStartTour)
            onStartTour();
    };

    prevButton.onClick  = [this] { selectLesson (selected - 1); };
    nextButton.onClick  = [this] { selectLesson (selected + 1); };
    closeButton.onClick = [this] { close(); };
}

LearnPanel::~LearnPanel()
{
    viewport.setViewedComponent (nullptr, false);
}

void LearnPanel::setLessons (std::vector<Lesson> newLessons)
{
    lessons = std::move (newLessons);
    lessonButtons.clear();

    for (int i = 0; i < (int) lessons.size(); ++i)
    {
        auto* b = lessonButtons.add (new juce::TextButton (juce::String (i + 1) + ".  " + lessons[(size_t) i].title));
        b->setWantsKeyboardFocus (false);
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
        b->setColour (juce::TextButton::buttonOnColourId, juce::Colour (VocLookAndFeel::accent).withAlpha (0.45f));
        b->onClick = [this, i] { selectLesson (i); };
        addAndMakeVisible (b);
    }

    resized();
}

void LearnPanel::open (int lessonIndex)
{
    if (auto* parent = getParentComponent())
        setBounds (parent->getLocalBounds());

    setVisible (true);
    toFront (true);
    selectLesson (juce::jlimit (0, juce::jmax (0, (int) lessons.size() - 1), lessonIndex));
    grabKeyboardFocus();
}

void LearnPanel::close()
{
    setVisible (false);

    if (auto* parent = getParentComponent(); parent != nullptr && parent->getWantsKeyboardFocus() && parent->isShowing())
        parent->grabKeyboardFocus();
}

void LearnPanel::selectLesson (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) lessons.size()))
        return;

    selected = index;

    for (int i = 0; i < lessonButtons.size(); ++i)
        lessonButtons[i]->setToggleState (i == selected, juce::dontSendNotification);

    showMeButton.setVisible (lessons[(size_t) selected].tourStep >= 0);
    prevButton.setEnabled (selected > 0);
    nextButton.setEnabled (selected + 1 < (int) lessons.size());

    lessonView->setLesson (&lessons[(size_t) selected], getLessonWidth());
    viewport.setViewPosition (0, 0);
}

juce::Rectangle<int> LearnPanel::getCardBounds() const
{
    return getLocalBounds().reduced (juce::jmax (16, (getWidth() - 980) / 2), juce::jmax (16, (getHeight() - 680) / 2));
}

void LearnPanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));

    const auto card = getCardBounds().toFloat();
    g.setColour (juce::Colour (VocLookAndFeel::bgDeep));
    g.fillRoundedRectangle (card, 14.0f);
    g.setColour (highlightColour.withAlpha (0.5f));
    g.drawRoundedRectangle (card, 14.0f, 1.5f);

    auto inner = getCardBounds().reduced (20);
    auto list = inner.removeFromLeft (listWidth);

    g.setColour (juce::Colour (VocLookAndFeel::bgPanel));
    g.fillRoundedRectangle (list.toFloat(), 10.0f);

    g.setColour (highlightColour);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("Learn", list.reduced (14, 0).removeFromTop (44), juce::Justification::centredLeft);

    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("Pick a lesson", list.reduced (14, 0).withTrimmedTop (34).removeFromTop (18),
                juce::Justification::centredLeft);
}

void LearnPanel::resized()
{
    auto inner = getCardBounds().reduced (20);
    auto list = inner.removeFromLeft (listWidth).reduced (8);
    list.removeFromTop (58);

    tourButton.setBounds (list.removeFromBottom (34));
    list.removeFromBottom (8);

    for (auto* b : lessonButtons)
    {
        b->setBounds (list.removeFromTop (32));
        list.removeFromTop (2);
    }

    inner.removeFromLeft (20);

    auto bottom = inner.removeFromBottom (36);
    closeButton.setBounds (bottom.removeFromRight (90));
    bottom.removeFromRight (8);
    nextButton.setBounds (bottom.removeFromRight (130));
    bottom.removeFromRight (8);
    prevButton.setBounds (bottom.removeFromRight (90));
    showMeButton.setBounds (bottom.removeFromLeft (150));
    inner.removeFromBottom (12);

    viewport.setBounds (inner);

    if (juce::isPositiveAndBelow (selected, (int) lessons.size()))
        lessonView->setLesson (&lessons[(size_t) selected], getLessonWidth());
}

int LearnPanel::getLessonWidth() const
{
    return juce::jmax (100, viewport.getWidth() - viewport.getScrollBarThickness() - 6);
}

bool LearnPanel::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
        close();
    else if (key == juce::KeyPress::downKey || key == juce::KeyPress::rightKey)
        selectLesson (selected + 1);
    else if (key == juce::KeyPress::upKey || key == juce::KeyPress::leftKey)
        selectLesson (selected - 1);

    return true;
}

void LearnPanel::mouseDown (const juce::MouseEvent& e)
{
    // Click outside the card closes it
    if (! getCardBounds().contains (e.getPosition()))
        close();
}
