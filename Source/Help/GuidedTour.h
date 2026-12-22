#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
/**
    Step-by-step coach marks: dims the window, spotlights one control and
    explains it in a speech bubble with Back / Next / Skip.

    Add it as the top-most child of an editor and keep it sized to the
    editor; it stays hidden until start() is called.
*/
class GuidedTour : public juce::Component,
                   private juce::Timer
{
public:
    struct Step
    {
        juce::String title;
        juce::String body;
        /** Control to spotlight; nullptr (or a hidden control) shows the bubble centred. */
        std::function<juce::Component*()> target;
        /** Optional part of the target to spotlight, in the target's coordinates. */
        std::function<juce::Rectangle<int>(juce::Component&)> area;
    };

    GuidedTour();

    void setSteps (std::vector<Step> newSteps);
    int getNumSteps() const noexcept { return (int) steps.size(); }

    void start (int stepIndex = 0);
    void finish();
    bool isRunning() const noexcept { return isVisible(); }

    /** Called when the tour closes (finished or skipped). */
    std::function<void()> onFinished;

    /** True the first time it is called for `key` on this machine (auto-start the tour once). */
    static bool isFirstRun (const juce::String& key);

    void paint (juce::Graphics& g) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;
    void mouseDown (const juce::MouseEvent&) override {}

private:
    void timerCallback() override;
    void showStep (int index);
    void layoutBubble();
    juce::TextLayout makeBodyLayout (float width) const;

    std::vector<Step> steps;
    int current = 0;

    juce::Rectangle<int> spotlight;   // empty when the step has no visible target
    juce::Rectangle<int> bubble;
    juce::Point<float> arrowTip;
    bool arrowFromTop = true;
    float pulse = 0.0f;

    juce::TextButton backButton { "Back" }, nextButton { "Next" }, skipButton { "Skip tour" };

    static constexpr int bubbleWidth = 360;
    static constexpr int padding = 18;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GuidedTour)
};
