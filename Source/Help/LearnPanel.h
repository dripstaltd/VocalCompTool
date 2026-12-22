#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
/**
    "Learn" tab: a list of very simple lessons, each a short explanation and
    numbered steps, with an optional "Show me" that jumps into the guided tour.

    Add it as a child of an editor and keep it sized to the editor; it stays
    hidden until open() is called.
*/
class LearnPanel : public juce::Component
{
public:
    struct Lesson
    {
        juce::String title;
        juce::String intro;
        juce::StringArray steps;
        juce::String tip;
        /** Tour step to jump to for "Show me", or -1 for none. */
        int tourStep = -1;
    };

    LearnPanel();
    ~LearnPanel() override;

    void setLessons (std::vector<Lesson> newLessons);
    void open (int lessonIndex = 0);
    void close();

    std::function<void(int /*tourStep*/)> onShowMe;
    std::function<void()> onStartTour;

    void paint (juce::Graphics& g) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    class LessonView;

    void selectLesson (int index);
    juce::Rectangle<int> getCardBounds() const;
    int getLessonWidth() const;

    std::vector<Lesson> lessons;
    int selected = 0;

    juce::OwnedArray<juce::TextButton> lessonButtons;
    std::unique_ptr<LessonView> lessonView;
    juce::Viewport viewport;
    juce::TextButton showMeButton { "Show me where" }, tourButton { "Start the tour" };
    juce::TextButton prevButton { "< Back" }, nextButton { "Next lesson >" }, closeButton { "Close" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LearnPanel)
};
