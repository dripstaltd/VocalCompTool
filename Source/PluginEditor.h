#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "CompToolbar.h"
#include "TransportBar.h"
#include "TimelineRuler.h"
#include "TakeLaneComponent.h"
#include "CompLaneComponent.h"
#include "BackingLaneComponent.h"
#include "VocLookAndFeel.h"
#include "Help/GuidedTour.h"
#include "Help/LearnPanel.h"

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
    bool keyStateChanged (bool) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void compChanged() override;
    void setUpHelp();   // PluginEditorHelp.cpp
    void timerCallback() override;
    void rebuildLanes();
    void layoutLanes();
    void updateViewRange();
    void pushTempoGrid();
    TempoGrid makeTempoGrid() const;
    int64_t snap (int64_t sample) const;

    void pickMixcraftTracks (const juce::File&);
    void fitProject();
    void importFiles (const juce::Array<juce::File>& files);
    void chooseBackingFile();
    void showSongPositionDialog();
    void exportComp();
    void saveToDaw();
    void cycleTakeColour (int takeIndex);
    void togglePreview();
    void toggleLoop (bool enabled);
    void focusTransport();
    void updatePreviewOutput();
    struct PreviewOutput;
    std::unique_ptr<PreviewOutput> output;
    unsigned lastBlock = 0;
    int stalledTicks = 0;
    bool spaceHeld = false;
    juce::ValueTree lastArrangement;
    bool useWindowsOutput = false;
    juce::TextButton outputButton { "Preview through Windows default audio" };
    juce::TextButton clearLoopButton { "Clear Loop" };
    juce::TextButton fitButton { "Fit" };
    void syncPreviewButton();
    void moveCursorTo (double seconds);
    double getCompEndSeconds() const;
    void setLoopRange (int64_t start, int64_t end, bool enableLoop);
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
    CompLaneComponent compLane;
    BackingLaneComponent backingLane;
    juce::Viewport laneViewport;
    juce::Component laneContainer;
    juce::OwnedArray<TakeLaneComponent> lanes;
    juce::Array<juce::File> laneFiles;
    juce::TooltipWindow tooltipWindow { this, 600 };

    TransportBar transport;
    juce::TextButton addTakeButton { "+Take" }, backingButton { "Backing" };
    juce::Label hintLabel;
    juce::Label statusLabel;

    double viewStartSec = 0.0;
    double viewSpanSec = 30.0;

    juce::TextButton guideButton { "Guide" }, learnButton { "Learn" };
    LearnPanel learnPanel;
    GuidedTour tour;   // last: destroyed first, its steps point at the members above

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalCompAudioProcessorEditor)
};
