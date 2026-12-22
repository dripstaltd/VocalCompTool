#include "LinkEditor.h"

namespace
{
    juce::String formatSongTime (double sec)
    {
        const int minutes = (int) (std::abs (sec) / 60.0);
        return juce::String (sec < 0.0 ? "-" : "") + juce::String (minutes) + ":"
             + juce::String::formatted ("%06.3f", std::abs (sec) - minutes * 60.0);
    }

    /** Accepts "83.5", "1:23.5", or "bar 17" / "b17" (needs the host tempo). */
    std::optional<double> parseSongTime (juce::String text, double bpm, int beatsPerBar)
    {
        text = text.trim().toLowerCase();

        if (text.isEmpty())
            return std::nullopt;

        if (text.startsWithChar ('b'))
        {
            const auto bar = text.retainCharacters ("0123456789.").getDoubleValue();

            if (bpm <= 0.0 || bar < 1.0)
                return std::nullopt;

            return (bar - 1.0) * beatsPerBar * 60.0 / bpm;
        }

        if (text.containsChar (':'))
            return text.upToFirstOccurrenceOf (":", false, false).getIntValue() * 60.0
                 + text.fromFirstOccurrenceOf (":", false, false).getDoubleValue();

        return text.getDoubleValue();
    }

    void styleHeader (juce::Label& l, const juce::String& text)
    {
        l.setText (text, juce::dontSendNotification);
        l.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        l.setColour (juce::Label::textColourId, juce::Colour (0xffd4b45a));
    }

    void styleInfo (juce::Label& l)
    {
        l.setFont (juce::FontOptions (12.0f));
        l.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.6f));
    }
}

//==============================================================================
void CompDragSource::paint (juce::Graphics& g)
{
    const auto file = getFile != nullptr ? getFile() : juce::File{};
    const bool ready = file.existsAsFile();
    auto r = getLocalBounds().toFloat().reduced (1.0f);

    g.setColour (juce::Colour (ready ? VocLookAndFeel::accent : VocLookAndFeel::bgSurface).withAlpha (ready ? 0.35f : 1.0f));
    g.fillRoundedRectangle (r, 6.0f);

    const float dash[] = { 5.0f, 4.0f };
    juce::Path outline;
    outline.addRoundedRectangle (r, 6.0f);
    juce::Path dashed;
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dash, 2);
    g.setColour (juce::Colours::white.withAlpha (ready ? 0.6f : 0.2f));
    g.fillPath (dashed);

    g.setColour (juce::Colours::white.withAlpha (ready ? 0.95f : 0.4f));
    g.setFont (juce::FontOptions (12.5f));
    g.drawFittedText (ready ? "Drag the comp onto a track - drop it at 0:00"
                            : "No comp yet - press Save to DAW in Vocal Comp",
                      getLocalBounds().reduced (8, 2), juce::Justification::centred, 2);
}

void CompDragSource::mouseDrag (const juce::MouseEvent& e)
{
    if (dragInProgress || e.getDistanceFromDragStart() < 5 || getFile == nullptr)
        return;

    const auto file = getFile();

    if (! file.existsAsFile())
        return;

    dragInProgress = true;
    juce::Component::SafePointer<CompDragSource> safe (this);

    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                               [safe]
                                                               {
                                                                   if (safe != nullptr)
                                                                       safe->dragInProgress = false;
                                                               });
}

//==============================================================================
VocalCompLinkEditor::VocalCompLinkEditor (VocalCompLinkProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setLookAndFeel (&lookAndFeel);
    setSize (760, 680);
    setResizable (true, true);
    setResizeLimits (680, 600, 1400, 1400);

    titleLabel.setText ("Vocal Comp Link", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    addAndMakeVisible (titleLabel);

    styleInfo (statusLabel);
    statusLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (statusLabel);

    styleHeader (takesHeader, "1.  Pick takes + backing");
    styleHeader (timingHeader, "2.  Line up with the song");
    styleHeader (compHeader, "3.  Comp, then bring it back");

    for (auto* l : { &takesHeader, &timingHeader, &compHeader })
        addAndMakeVisible (l);

    for (auto* l : { &folderLabel, &backingLabel, &tempoLabel, &compLabel, &appLabel,
                     &songStartLabel, &sessionLabel, &gainLabel })
    {
        styleInfo (*l);
        addAndMakeVisible (l);
    }

    folderLabel.setMinimumHorizontalScale (0.6f);
    backingLabel.setMinimumHorizontalScale (0.6f);
    appLabel.setMinimumHorizontalScale (0.6f);

    for (auto* b : { &chooseFolderButton, &refreshButton, &selectAllButton, &selectNoneButton,
                     &setBackingButton, &chooseBackingButton, &clearBackingButton, &usePlayheadButton,
                     &openButton, &revealButton, &locateAppButton })
        addAndMakeVisible (b);

    openButton.setColour (juce::TextButton::buttonColourId, juce::Colour (VocLookAndFeel::accentWarm));

    //---- Takes ----------------------------------------------------------------
    chooseFolderButton.setTooltip ("The folder your DAW records vocal takes into");
    chooseFolderButton.onClick = [this]
    {
        chooser = std::make_shared<juce::FileChooser> ("Folder your takes are recorded into", processorRef.takesFolder);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto dir = fc.getResult();

                                  if (dir.isDirectory())
                                  {
                                      processorRef.takesFolder = dir;
                                      refreshFolder();
                                  }
                              });
    };

    refreshButton.onClick = [this] { refreshFolder(); };

    subfoldersToggle.setToggleState (processorRef.includeSubfolders, juce::dontSendNotification);
    subfoldersToggle.onClick = [this]
    {
        processorRef.includeSubfolders = subfoldersToggle.getToggleState();
        refreshFolder();
    };
    addAndMakeVisible (subfoldersToggle);

    filterEditor.setTextToShowWhenEmpty ("Filter by name...", juce::Colours::white.withAlpha (0.35f));
    filterEditor.onTextChange = [this] { applyFilter(); };
    addAndMakeVisible (filterEditor);

    takesList.setMultipleSelectionEnabled (true);
    takesList.setClickingTogglesRowSelection (true);
    takesList.setRowHeight (24);
    takesList.setColour (juce::ListBox::backgroundColourId, juce::Colour (VocLookAndFeel::bgPanel));
    addAndMakeVisible (takesList);

    selectAllButton.onClick = [this]
    {
        if (getNumRows() > 0)
            takesList.selectRangeOfRows (0, getNumRows() - 1);
    };
    selectNoneButton.onClick = [this]
    {
        processorRef.selectedTakes.clear();
        restoreSelection();
    };

    setBackingButton.setTooltip ("Use the last clicked row as the backing mix (export it from the DAW with vocals muted)");
    setBackingButton.onClick = [this]
    {
        const int row = takesList.getLastRowSelected();

        if (! juce::isPositiveAndBelow (row, (int) visibleEntries.size()))
        {
            setStatus ("Click the backing mix in the list first.", true);
            return;
        }

        processorRef.backingFile = visibleEntries[(size_t) row].file;
        processorRef.selectedTakes.removeAllInstancesOf (processorRef.backingFile);
        restoreSelection();
        refreshBackingLabel();
    };

    chooseBackingButton.onClick = [this]
    {
        chooser = std::make_shared<juce::FileChooser> ("Backing mix (exported from the DAW, vocals muted)",
                                                       processorRef.backingFile.existsAsFile() ? processorRef.backingFile
                                                                                               : processorRef.takesFolder,
                                                       "*.wav;*.aif;*.aiff;*.flac;*.mp3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile())
                                  {
                                      processorRef.backingFile = fc.getResult();
                                      refreshBackingLabel();
                                      takesList.repaint();
                                  }
                              });
    };

    clearBackingButton.onClick = [this]
    {
        processorRef.backingFile = juce::File{};
        refreshBackingLabel();
        takesList.repaint();
    };

    //---- Timing ---------------------------------------------------------------
    songStartEditor.setTooltip ("Song time where the takes' audio files begin: m:ss.sss, seconds, or \"bar 17\"");
    songStartEditor.onReturnKey = [this] { commitSongStart(); };
    songStartEditor.onFocusLost = [this] { commitSongStart(); };
    addAndMakeVisible (songStartEditor);

    usePlayheadButton.setTooltip ("Park the DAW playhead at the start of the take clips, then click");
    usePlayheadButton.onClick = [this]
    {
        processorRef.songOffsetSec = processorRef.getHostPlayheadSeconds();
        songStartEditor.setText (formatSongTime (processorRef.songOffsetSec), false);
        setStatus ("Takes start set from the DAW playhead.");
    };

    //---- Comp -----------------------------------------------------------------
    sessionNameEditor.setText (processorRef.sessionName, false);
    sessionNameEditor.setTooltip ("One session per vocal part, e.g. Lead Vocal, Harmony 1");
    sessionNameEditor.onTextChange = [this]
    {
        processorRef.sessionName = sessionNameEditor.getText();
        refreshCompStatus();
    };
    addAndMakeVisible (sessionNameEditor);

    openButton.onClick = [this]
    {
        commitSongStart();
        const auto error = processorRef.openInVocalComp();

        if (error.isNotEmpty())
            setStatus (error, true);
        else
            setStatus ("Opened " + juce::String (processorRef.selectedTakes.size()) + " take(s) in Vocal Comp.");
    };

    dragSource.getFile = [this] { return processorRef.getCompFile(); };
    addAndMakeVisible (dragSource);

    playCompToggle.setToggleState (processorRef.playComp.load(), juce::dontSendNotification);
    playCompToggle.setTooltip ("Play the returned comp on this track, locked to the DAW timeline");
    playCompToggle.onClick = [this] { processorRef.playComp.store (playCompToggle.getToggleState()); };
    addAndMakeVisible (playCompToggle);

    replaceInputToggle.setToggleState (processorRef.replaceInput.load(), juce::dontSendNotification);
    replaceInputToggle.setTooltip ("Silence this track's own audio while the comp plays (use when Link sits on the original vocal track)");
    replaceInputToggle.onClick = [this] { processorRef.replaceInput.store (replaceInputToggle.getToggleState()); };
    addAndMakeVisible (replaceInputToggle);

    gainSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    gainSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
    gainSlider.setRange (0.0, 1.5, 0.01);
    gainSlider.setValue (processorRef.compGain.load(), juce::dontSendNotification);
    gainSlider.onValueChange = [this] { processorRef.compGain.store ((float) gainSlider.getValue()); };
    addAndMakeVisible (gainSlider);

    revealButton.onClick = [this]
    {
        const auto comp = processorRef.getCompFile();

        if (comp.existsAsFile())
            comp.revealToUser();
        else if (processorRef.getSessionFile().getParentDirectory().isDirectory())
            processorRef.getSessionFile().getParentDirectory().revealToUser();
    };

    locateAppButton.onClick = [this]
    {
        chooser = std::make_shared<juce::FileChooser> ("Locate Vocal Comp.exe", processorRef.findVocalCompApp(), "*.exe");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile())
                                  {
                                      processorRef.setVocalCompApp (fc.getResult());
                                      refreshAppLabel();
                                  }
                              });
    };

    processorRef.addChangeListener (this);
    songStartEditor.setText (formatSongTime (processorRef.songOffsetSec), false);
    refreshFolder();
    refreshBackingLabel();
    refreshCompStatus();
    refreshAppLabel();
    setStatus ("New here? Click Guide or Learn.");
    setUpHelp();
    resized();
    startTimerHz (4);

    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<VocalCompLinkEditor> (this)]
    {
        if (safe != nullptr && GuidedTour::isFirstRun ("link"))
            safe->tour.start();
    });
}

bool VocalCompLinkEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::F1Key)
    {
        learnPanel.open();
        return true;
    }

    return false;
}

VocalCompLinkEditor::~VocalCompLinkEditor()
{
    processorRef.removeChangeListener (this);
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void VocalCompLinkEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (VocLookAndFeel::bgDeep));
}

void VocalCompLinkEditor::resized()
{
    auto area = getLocalBounds().reduced (14, 12);
    const int gap = 6;

    auto place = [gap] (juce::Rectangle<int>& row, juce::Component& c, int w)
    {
        c.setBounds (row.removeFromLeft (w));
        row.removeFromLeft (gap);
    };

    learnPanel.setBounds (getLocalBounds());
    tour.setBounds (getLocalBounds());

    auto top = area.removeFromTop (28);
    titleLabel.setBounds (top.removeFromLeft (200));
    learnButton.setBounds (top.removeFromRight (70));
    top.removeFromRight (6);
    guideButton.setBounds (top.removeFromRight (70));
    top.removeFromRight (10);
    statusLabel.setBounds (top);
    area.removeFromTop (8);

    // Bottom sections first so the list takes whatever height remains
    auto footer = area.removeFromBottom (26);
    locateAppButton.setBounds (footer.removeFromRight (150));
    appLabel.setBounds (footer);
    area.removeFromBottom (10);

    auto gainRow = area.removeFromBottom (26);
    place (gainRow, gainLabel, 80);
    place (gainRow, gainSlider, 220);
    revealButton.setBounds (gainRow.removeFromRight (140));
    area.removeFromBottom (gap);

    auto returnRow = area.removeFromBottom (46);
    auto toggles = returnRow.removeFromRight (170);
    playCompToggle.setBounds (toggles.removeFromTop (23));
    replaceInputToggle.setBounds (toggles);
    returnRow.removeFromRight (gap);
    dragSource.setBounds (returnRow);
    area.removeFromBottom (gap);

    compLabel.setBounds (area.removeFromBottom (20));
    area.removeFromBottom (gap);

    auto sessionRow = area.removeFromBottom (32);
    place (sessionRow, sessionLabel, 60);
    place (sessionRow, sessionNameEditor, 180);
    openButton.setBounds (sessionRow);
    area.removeFromBottom (gap);
    compHeader.setBounds (area.removeFromBottom (20));
    area.removeFromBottom (10);

    auto timingRow = area.removeFromBottom (28);
    place (timingRow, songStartLabel, 100);
    place (timingRow, songStartEditor, 110);
    place (timingRow, usePlayheadButton, 110);
    tempoLabel.setBounds (timingRow);
    area.removeFromBottom (gap);
    timingHeader.setBounds (area.removeFromBottom (20));
    area.removeFromBottom (10);

    takesHeader.setBounds (area.removeFromTop (20));
    area.removeFromTop (gap);

    auto folderRow = area.removeFromTop (28);
    subfoldersToggle.setBounds (folderRow.removeFromRight (100));
    folderRow.removeFromRight (gap);
    refreshButton.setBounds (folderRow.removeFromRight (74));
    folderRow.removeFromRight (gap);
    chooseFolderButton.setBounds (folderRow.removeFromRight (124));
    folderRow.removeFromRight (gap);
    folderLabel.setBounds (folderRow);
    area.removeFromTop (gap);

    auto filterRow = area.removeFromTop (26);
    setBackingButton.setBounds (filterRow.removeFromRight (120));
    filterRow.removeFromRight (gap);
    selectNoneButton.setBounds (filterRow.removeFromRight (56));
    filterRow.removeFromRight (gap);
    selectAllButton.setBounds (filterRow.removeFromRight (48));
    filterRow.removeFromRight (gap);
    filterEditor.setBounds (filterRow);
    area.removeFromTop (gap);

    auto backingRow = area.removeFromBottom (28);
    clearBackingButton.setBounds (backingRow.removeFromRight (64));
    backingRow.removeFromRight (gap);
    chooseBackingButton.setBounds (backingRow.removeFromRight (90));
    backingRow.removeFromRight (gap);
    backingLabel.setBounds (backingRow);
    area.removeFromBottom (gap);

    takesList.setBounds (area);
}

//==============================================================================
int VocalCompLinkEditor::getNumRows()
{
    return (int) visibleEntries.size();
}

void VocalCompLinkEditor::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (! juce::isPositiveAndBelow (row, (int) visibleEntries.size()))
        return;

    const auto& e = visibleEntries[(size_t) row];
    const bool isBacking = e.file == processorRef.backingFile;

    if (selected)
        g.fillAll (juce::Colour (VocLookAndFeel::accent).withAlpha (0.25f));
    else if (row % 2 == 1)
        g.fillAll (juce::Colours::white.withAlpha (0.02f));

    // Checkbox
    auto box = juce::Rectangle<float> (8.0f, (float) height * 0.5f - 7.0f, 14.0f, 14.0f);
    g.setColour (juce::Colours::white.withAlpha (selected ? 0.9f : 0.35f));
    g.drawRoundedRectangle (box, 3.0f, 1.2f);

    if (selected)
    {
        juce::Path tick;
        tick.startNewSubPath (box.getX() + 3.0f, box.getCentreY());
        tick.lineTo (box.getX() + 6.0f, box.getBottom() - 3.5f);
        tick.lineTo (box.getRight() - 3.0f, box.getY() + 3.5f);
        g.strokePath (tick, juce::PathStrokeType (1.8f));
    }

    const int minutes = (int) (e.lengthSec / 60.0);
    const auto length = juce::String (minutes) + ":" + juce::String::formatted ("%04.1f", e.lengthSec - minutes * 60.0);

    g.setFont (juce::FontOptions (12.5f));
    g.setColour (juce::Colours::white.withAlpha (0.92f));

    auto text = juce::Rectangle<int> (30, 0, width - 30, height);
    auto right = text.removeFromRight (230);
    g.drawText (e.file.getFileName(), text.reduced (2, 0), juce::Justification::centredLeft, true);

    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.drawText (length, right.removeFromLeft (70), juce::Justification::centredRight, false);
    g.drawText (e.modified.formatted ("%d %b  %H:%M"), right.reduced (8, 0), juce::Justification::centredRight, false);

    if (isBacking)
    {
        auto tag = juce::Rectangle<float> ((float) text.getRight() - 66.0f, (float) height * 0.5f - 8.0f, 62.0f, 16.0f);
        g.setColour (juce::Colour (0xff9aa5b1).withAlpha (0.35f));
        g.fillRoundedRectangle (tag, 4.0f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText ("BACKING", tag, juce::Justification::centred, false);
    }
}

void VocalCompLinkEditor::selectedRowsChanged (int)
{
    if (restoringSelection)
        return;

    // Keep selections that the filter currently hides
    juce::Array<juce::File> next;

    for (const auto& f : processorRef.selectedTakes)
    {
        const bool visible = std::any_of (visibleEntries.begin(), visibleEntries.end(),
                                          [&f] (const auto& e) { return e.file == f; });
        if (! visible)
            next.add (f);
    }

    for (int i = 0; i < (int) visibleEntries.size(); ++i)
        if (takesList.isRowSelected (i) && visibleEntries[(size_t) i].file != processorRef.backingFile)
            next.add (visibleEntries[(size_t) i].file);

    processorRef.selectedTakes = next;
    setStatus (juce::String (next.size()) + " take(s) selected.");
}

//==============================================================================
void VocalCompLinkEditor::refreshFolder()
{
    const auto& folder = processorRef.takesFolder;
    folderLabel.setText (folder.isDirectory() ? folder.getFullPathName() : "No folder chosen",
                         juce::dontSendNotification);

    allEntries = processorRef.scanTakesFolder();
    applyFilter();
    refreshCompStatus();
}

void VocalCompLinkEditor::applyFilter()
{
    const auto filter = filterEditor.getText().trim();
    visibleEntries.clear();

    for (const auto& e : allEntries)
        if (filter.isEmpty() || e.file.getFileName().containsIgnoreCase (filter))
            visibleEntries.push_back (e);

    takesList.updateContent();
    restoreSelection();
}

void VocalCompLinkEditor::restoreSelection()
{
    const juce::ScopedValueSetter<bool> svs (restoringSelection, true);
    juce::SparseSet<int> rows;

    for (int i = 0; i < (int) visibleEntries.size(); ++i)
        if (processorRef.selectedTakes.contains (visibleEntries[(size_t) i].file))
            rows.addRange ({ i, i + 1 });

    takesList.setSelectedRows (rows, juce::dontSendNotification);
    takesList.repaint();
}

void VocalCompLinkEditor::refreshBackingLabel()
{
    const auto& b = processorRef.backingFile;
    backingLabel.setText (b.existsAsFile() ? "Backing:  " + b.getFileName()
                                           : "Backing:  none - export a mix from the DAW with vocals muted",
                          juce::dontSendNotification);
}

void VocalCompLinkEditor::refreshCompStatus()
{
    const auto comp = processorRef.getCompFile();
    juce::String text;

    if (processorRef.isCompLoaded() && comp.existsAsFile())
        text << "Comp v" << processorRef.getCompVersion() << " loaded  ("
             << formatSongTime (processorRef.getCompLengthSeconds()) << ")  -  saved "
             << processorRef.getCompWrittenAt();
    else if (comp.existsAsFile())
        text << "Comp found: " << comp.getFileName();
    else
        text << "Session: " << (processorRef.getSessionFile() == juce::File{}
                                    ? juce::String ("choose a folder first")
                                    : processorRef.getSessionFile().getFullPathName());

    compLabel.setText (text, juce::dontSendNotification);
    dragSource.repaint();
}

void VocalCompLinkEditor::refreshAppLabel()
{
    const auto app = processorRef.findVocalCompApp();
    appLabel.setText (app.existsAsFile() ? "Vocal Comp:  " + app.getFullPathName()
                                         : "Vocal Comp.exe not found - run it once, or locate it",
                      juce::dontSendNotification);
    appLabel.setColour (juce::Label::textColourId, app.existsAsFile() ? juce::Colours::white.withAlpha (0.4f)
                                                                     : juce::Colour (0xffff8a65));
}

void VocalCompLinkEditor::commitSongStart()
{
    const int beats = processorRef.getHostTimeSigNumerator();

    if (auto sec = parseSongTime (songStartEditor.getText(), processorRef.getHostBpm(), beats))
        processorRef.songOffsetSec = *sec;

    songStartEditor.setText (formatSongTime (processorRef.songOffsetSec), false);
}

void VocalCompLinkEditor::setStatus (const juce::String& text, bool isError)
{
    statusLabel.setText (text, juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId, isError ? juce::Colour (0xffff8a65)
                                                              : juce::Colours::white.withAlpha (0.6f));
}

void VocalCompLinkEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (! songStartEditor.hasKeyboardFocus (true))
        songStartEditor.setText (formatSongTime (processorRef.songOffsetSec), false);

    refreshCompStatus();
}

void VocalCompLinkEditor::timerCallback()
{
    juce::String t;
    const double bpm = processorRef.getHostBpm();

    if (bpm > 0.0)
        t << "DAW:  " << juce::String (bpm, 1) << " bpm  " << processorRef.getHostTimeSigNumerator()
          << "/" << processorRef.getHostTimeSigDenominator() << "   ";

    t << "playhead " << formatSongTime (processorRef.getHostPlayheadSeconds());
    tempoLabel.setText (t, juce::dontSendNotification);
}
