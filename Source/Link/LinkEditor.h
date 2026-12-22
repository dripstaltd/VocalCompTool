#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "LinkProcessor.h"
#include "../VocLookAndFeel.h"
#include "../Help/GuidedTour.h"
#include "../Help/LearnPanel.h"

//==============================================================================
/** Drag the returned comp WAV out of the plug-in onto a DAW track. */
class CompDragSource : public juce::Component
{
public:
    std::function<juce::File()> getFile;

    void paint (juce::Graphics& g) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { dragInProgress = false; }

private:
    bool dragInProgress = false;
};

//==============================================================================
class VocalCompLinkEditor : public juce::AudioProcessorEditor,
                            private juce::ListBoxModel,
                            private juce::ChangeListener,
                            private juce::Timer
{
public:
    explicit VocalCompLinkEditor (VocalCompLinkProcessor&);
    ~VocalCompLinkEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;

private:
    void setUpHelp();   // LinkEditorHelp.cpp
    // ListBoxModel
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override;
    void selectedRowsChanged (int lastRowSelected) override;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void refreshFolder();
    void applyFilter();
    void restoreSelection();
    void refreshBackingLabel();
    void refreshCompStatus();
    void refreshAppLabel();
    void commitSongStart();
    void setStatus (const juce::String& text, bool isError = false);

    VocalCompLinkProcessor& processorRef;
    VocLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltipWindow { this, 600 };

    std::vector<VocalCompLinkProcessor::FolderEntry> allEntries, visibleEntries;
    bool restoringSelection = false;

    juce::Label titleLabel, statusLabel;
    juce::Label takesHeader, timingHeader, compHeader;

    juce::Label folderLabel;
    juce::TextButton chooseFolderButton { "Choose Folder..." }, refreshButton { "Refresh" };
    juce::ToggleButton subfoldersToggle { "Subfolders" };

    juce::TextEditor filterEditor;
    juce::TextButton selectAllButton { "All" }, selectNoneButton { "None" }, setBackingButton { "Set as Backing" };
    juce::ListBox takesList { "takes", this };

    juce::Label backingLabel;
    juce::TextButton chooseBackingButton { "Choose..." }, clearBackingButton { "Clear" };

    juce::Label songStartLabel { {}, "Takes start at" };
    juce::TextEditor songStartEditor;
    juce::TextButton usePlayheadButton { "Use Playhead" };
    juce::Label tempoLabel;

    juce::Label sessionLabel { {}, "Session" };
    juce::TextEditor sessionNameEditor;
    juce::TextButton openButton { "Open in Vocal Comp" };

    juce::Label compLabel;
    CompDragSource dragSource;
    juce::ToggleButton playCompToggle { "Play comp in sync" }, replaceInputToggle { "Mute track input" };
    juce::Label gainLabel { {}, "Comp level" };
    juce::Slider gainSlider;
    juce::TextButton revealButton { "Show in Explorer" };

    juce::Label appLabel;
    juce::TextButton locateAppButton { "Locate Vocal Comp..." };

    std::shared_ptr<juce::FileChooser> chooser;

    juce::TextButton guideButton { "Guide" }, learnButton { "Learn" };
    LearnPanel learnPanel;
    GuidedTour tour;   // last: destroyed first, its steps point at the members above

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalCompLinkEditor)
};
