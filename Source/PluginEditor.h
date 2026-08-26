#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "CompToolbar.h"
#include "TimelineRuler.h"
#include "TakeLaneComponent.h"
#include "VocLookAndFeel.h"

//==============================================================================
class VocalCompAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private CompEngine::Listener,
                                      private juce::Timer,
                                      private juce::FileDragAndDropTarget
{
public:
    explicit VocalCompAudioProcessorEditor (VocalCompAudioProcessor&);
    ~VocalCompAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void compChanged() override;
    void timerCallback() override;
    void rebuildLanes();
    void updateViewRange();
    void importFiles (const juce::Array<juce::File>& files);
    void exportComp();
    void saveToMixcraft();
    void cycleTakeColour (int takeIndex);
    void togglePreview();
    void syncPreviewButton();
    void zoomAround (double anchorSec, float wheelDeltaY);
    void panTimeline (float wheelDelta);
    void handleTimelineWheel (double anchorSec,
                              const juce::MouseEvent& e,
                              const juce::MouseWheelDetails& wheel);

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    VocalCompAudioProcessor& processorRef;
    VocLookAndFeel lookAndFeel;

    CompToolbar toolbar;
    TimelineRuler ruler;
    juce::Viewport laneViewport;
    juce::Component laneContainer;
    juce::OwnedArray<TakeLaneComponent> lanes;

    juce::Label hintLabel;
    juce::Label titleLabel;

    double viewStartSec = 0.0;
    double viewSpanSec = 30.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalCompAudioProcessorEditor)
};
