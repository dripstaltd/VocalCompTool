#include "PluginEditor.h"

//==============================================================================
VocalCompAudioProcessorEditor::VocalCompAudioProcessorEditor (VocalCompAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setLookAndFeel (&lookAndFeel);
    setSize (1100, 640);
    setResizable (true, true);
    setResizeLimits (860, 460, 2400, 1400);
    setWantsKeyboardFocus (true);

    titleLabel.setText ("Vocal Comp", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible (titleLabel);

    hintLabel.setText ("Mixcraft: right-click take -> Edit in external editor -> Edit A Copy. "
                       "Swipe to build the comp, then Save to Mixcraft.",
                       juce::dontSendNotification);
    hintLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.48f));
    hintLabel.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (hintLabel);

    addAndMakeVisible (toolbar);
    addAndMakeVisible (ruler);
    addAndMakeVisible (laneViewport);
    laneViewport.setViewedComponent (&laneContainer, false);
    laneViewport.setScrollBarsShown (true, false);

    toolbar.importButton.onClick = [this]
    {
        auto chooser = std::make_shared<juce::FileChooser> (
            "Import vocal takes",
            juce::File{},
            "*.wav;*.aif;*.aiff;*.flac;*.mp3");

        chooser->launchAsync (juce::FileBrowserComponent::openMode
                              | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                              [this, chooser] (const juce::FileChooser& fc)
                              {
                                  importFiles (fc.getResults());
                              });
    };

    toolbar.clearCompButton.onClick = [this]
    {
        processorRef.getCompEngine().clearRegions();
    };

    toolbar.exportButton.onClick = [this] { exportComp(); };

    toolbar.saveMixcraftButton.onClick = [this] { saveToMixcraft(); };

    toolbar.autoAlignButton.onClick = [this]
    {
        if (processorRef.getCompEngine().getNumTakes() < 2)
        {
            juce::AlertWindow::showMessageBoxAsync (
                juce::AlertWindow::InfoIcon,
                "Auto-Align",
                "Import at least two takes first.");
            return;
        }

        const int n = processorRef.getCompEngine().autoAlignTakes (0);
        juce::AlertWindow::showMessageBoxAsync (
            juce::AlertWindow::InfoIcon,
            "Auto-Align",
            n > 0 ? ("Adjusted " + juce::String (n) + " take(s) to match Take 1.\n"
                     "Fine-tune with each lane's -10 / +10 buttons if needed.")
                  : "Takes already look aligned to Take 1.");
    };

    toolbar.resetOffsetsButton.onClick = [this]
    {
        processorRef.getCompEngine().resetAllOffsets();
    };

    toolbar.previewButton.onClick = [this] { togglePreview(); };
    toolbar.previewButton.setTooltip ("Preview the current comp (Space)");

    toolbar.crossfadeSlider.onValueChange = [this]
    {
        const double ms = toolbar.crossfadeSlider.getValue();
        const int samples = (int) std::llround (ms * 0.001 * processorRef.getCurrentSampleRate());
        processorRef.getCompEngine().setCrossfadeSamples (samples);
    };

    toolbar.zoomSlider.onValueChange = [this]
    {
        const double newSpan = toolbar.zoomSlider.getValue();
        const double center = viewStartSec + viewSpanSec * 0.5;
        viewSpanSec = newSpan;
        viewStartSec = juce::jmax (0.0, center - newSpan * 0.5);
        updateViewRange();
    };

    ruler.onSeek = [this] (double sec)
    {
        const double sr = juce::jmax (1.0, processorRef.getCurrentSampleRate());
        processorRef.setPreviewStartPosition ((int64_t) std::llround (sec * sr));

        // If preview was running, stop and park at the new cue
        if (processorRef.isPreviewPlaying())
            processorRef.setPreviewPlaying (false);

        syncPreviewButton();
        grabKeyboardFocus();
    };

    ruler.onWheel = [this] (double anchorSec, const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
    {
        handleTimelineWheel (anchorSec, e, wheel);
    };

    processorRef.getCompEngine().addListener (this);
    rebuildLanes();
    startTimerHz (30);
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<VocalCompAudioProcessorEditor> (this)]
    {
        if (safe != nullptr)
            safe->grabKeyboardFocus();
    });
}

VocalCompAudioProcessorEditor::~VocalCompAudioProcessorEditor()
{
    processorRef.getCompEngine().removeListener (this);
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void VocalCompAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (VocLookAndFeel::bgDeep));

    juce::ColourGradient grad (juce::Colour (0xff18201c), 0.0f, 0.0f,
                               juce::Colour (VocLookAndFeel::bgDeep), 0.0f, 140.0f, false);
    g.setGradientFill (grad);
    g.fillRect (0, 0, getWidth(), 130);

    g.setColour (juce::Colours::white.withAlpha (0.04f));
    g.fillRect (0, 128, getWidth(), 1);
}

void VocalCompAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (14, 12);
    titleLabel.setBounds (area.removeFromTop (26));
    hintLabel.setBounds (area.removeFromTop (20));
    area.removeFromTop (8);
    toolbar.setBounds (area.removeFromTop (72));
    area.removeFromTop (10);

    auto rulerRow = area.removeFromTop (26);
    ruler.setBounds (rulerRow.withTrimmedLeft (TakeLaneComponent::gutterWidth));
    area.removeFromTop (6);
    laneViewport.setBounds (area);
    rebuildLanes();
}

void VocalCompAudioProcessorEditor::mouseDown (const juce::MouseEvent&)
{
    grabKeyboardFocus();
}

bool VocalCompAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey)
    {
        togglePreview();
        return true;
    }

    return false;
}

//==============================================================================
void VocalCompAudioProcessorEditor::compChanged()
{
    rebuildLanes();
}

void VocalCompAudioProcessorEditor::togglePreview()
{
    processorRef.togglePreviewPlaying();
    syncPreviewButton();
    grabKeyboardFocus();
}

void VocalCompAudioProcessorEditor::syncPreviewButton()
{
    toolbar.previewButton.setButtonText (processorRef.isPreviewPlaying() ? "Stop" : "Preview");
}

void VocalCompAudioProcessorEditor::timerCallback()
{
    const double sr = juce::jmax (1.0, processorRef.getCurrentSampleRate());
    double playSec = 0.0;

    // Standalone audio callbacks advance a synthetic sample clock even when idle.
    // Only follow the host playhead while the host is actually transporting.
    if (processorRef.isHostPlaying())
        playSec = (double) processorRef.getPlayheadSample() / sr;
    else
        playSec = (double) processorRef.getPreviewPosition() / sr;

    if (processorRef.isHostPlaying() || processorRef.isPreviewPlaying())
    {
        if (playSec > viewStartSec + viewSpanSec * 0.85)
            viewStartSec = juce::jmax (0.0, playSec - viewSpanSec * 0.15);
        else if (playSec < viewStartSec)
            viewStartSec = juce::jmax (0.0, playSec);
    }

    ruler.setPlayheadSeconds (playSec);
    ruler.setVisibleRange (viewStartSec, viewStartSec + viewSpanSec);

    for (auto* lane : lanes)
    {
        lane->setPlayheadSeconds (playSec);
        lane->setVisibleRange (viewStartSec, viewStartSec + viewSpanSec);
    }

    const int nTakes = processorRef.getCompEngine().getNumTakes();
    const int nRegions = processorRef.getCompEngine().getNumRegions();

    juce::String transport = "idle";
    if (processorRef.isHostPlaying())
        transport = "synced";
    else if (processorRef.isPreviewPlaying())
        transport = "preview";

    juce::String status = juce::String (nTakes) + " takes  |  "
                        + juce::String (nRegions) + " regions  |  "
                        + transport;

    if (processorRef.hasMixcraftReturnFile())
        status = "Mixcraft linked  |  " + status;

    toolbar.statusLabel.setText (status, juce::dontSendNotification);
    syncPreviewButton();
}

void VocalCompAudioProcessorEditor::updateViewRange()
{
    ruler.setVisibleRange (viewStartSec, viewStartSec + viewSpanSec);

    for (auto* lane : lanes)
        lane->setVisibleRange (viewStartSec, viewStartSec + viewSpanSec);
}

void VocalCompAudioProcessorEditor::panTimeline (float wheelDelta)
{
    if (std::abs (wheelDelta) < 1.0e-6f)
        return;

    // Scroll up / away pans earlier (left)
    viewStartSec = juce::jmax (0.0, viewStartSec - (double) wheelDelta * viewSpanSec * 0.12);
    updateViewRange();
}

void VocalCompAudioProcessorEditor::handleTimelineWheel (double anchorSec,
                                                         const juce::MouseEvent& e,
                                                         const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isShiftDown())
    {
        const float delta = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX
                                                                             : wheel.deltaY;
        panTimeline (delta);
        return;
    }

    zoomAround (anchorSec, wheel.deltaY);
}

void VocalCompAudioProcessorEditor::zoomAround (double anchorSec, float wheelDeltaY)
{
    if (std::abs (wheelDeltaY) < 1.0e-6f)
        return;

    const double minSpan = toolbar.zoomSlider.getMinimum();
    const double maxSpan = toolbar.zoomSlider.getMaximum();
    const double oldSpan = juce::jmax (0.01, viewSpanSec);

    // Scroll up / away => zoom in (smaller span), keep time under cursor fixed
    const double factor = std::exp ((double) -wheelDeltaY * 0.45);
    const double newSpan = juce::jlimit (minSpan, maxSpan, oldSpan * factor);

    if (std::abs (newSpan - oldSpan) < 1.0e-6)
        return;

    const double fraction = juce::jlimit (0.0, 1.0, (anchorSec - viewStartSec) / oldSpan);
    viewSpanSec = newSpan;
    viewStartSec = juce::jmax (0.0, anchorSec - fraction * newSpan);

    toolbar.zoomSlider.setValue (viewSpanSec, juce::dontSendNotification);
    updateViewRange();
}

void VocalCompAudioProcessorEditor::rebuildLanes()
{
    lanes.clear();
    laneContainer.removeAllChildren();

    const int n = processorRef.getCompEngine().getNumTakes();
    const int laneH = 108;
    const int width = juce::jmax (laneViewport.getWidth(), 600);

    laneContainer.setSize (width, juce::jmax (laneViewport.getHeight(), n * (laneH + 8) + 8));

    for (int i = 0; i < n; ++i)
    {
        auto* lane = lanes.add (new TakeLaneComponent (processorRef, i));
        laneContainer.addAndMakeVisible (lane);
        lane->setBounds (0, 4 + i * (laneH + 8), width, laneH);
        lane->setVisibleRange (viewStartSec, viewStartSec + viewSpanSec);

        lane->onDeleteClicked = [this, i]
        {
            processorRef.getCompEngine().removeTake (i);
        };

        lane->onColourClicked = [this, i] { cycleTakeColour (i); };
        lane->onMuteToggled = [this] { repaint(); };
        lane->onWheel = [this] (double anchorSec, const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
        {
            handleTimelineWheel (anchorSec, e, wheel);
        };
        lane->refreshOffsetLabel();
    }

    if (n == 0)
        laneContainer.setSize (width, juce::jmax (120, laneViewport.getHeight()));
}

void VocalCompAudioProcessorEditor::cycleTakeColour (int takeIndex)
{
    auto* take = processorRef.getCompEngine().getTake (takeIndex);
    if (take == nullptr)
        return;

    int idx = 0;
    for (int i = 0; i < CompEngine::numLaneColours; ++i)
        if (CompEngine::laneColour (i) == take->colour)
            idx = i;

    processorRef.getCompEngine().setTakeColour (takeIndex, CompEngine::laneColour (idx + 1));
}

void VocalCompAudioProcessorEditor::importFiles (const juce::Array<juce::File>& files)
{
    const double sr = processorRef.getCurrentSampleRate() > 0.0
                        ? processorRef.getCurrentSampleRate()
                        : 44100.0;

    int imported = 0;

    for (const auto& f : files)
        if (processorRef.getCompEngine().importTake (f, sr))
            ++imported;

    if (imported == 0 && ! files.isEmpty())
    {
        juce::AlertWindow::showMessageBoxAsync (
            juce::AlertWindow::WarningIcon,
            "Import failed",
            "Could not read the selected audio files.");
    }
}

void VocalCompAudioProcessorEditor::exportComp()
{
    if (processorRef.getCompEngine().getNumRegions() == 0)
    {
        juce::AlertWindow::showMessageBoxAsync (
            juce::AlertWindow::InfoIcon,
            "Nothing to export",
            "Swipe across one or more takes to build a comp first.");
        return;
    }

    auto chooser = std::make_shared<juce::FileChooser> (
        "Export assembled vocal",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
            .getChildFile ("VocalComp.wav"),
        "*.wav");

    chooser->launchAsync (juce::FileBrowserComponent::saveMode
                          | juce::FileBrowserComponent::canSelectFiles
                          | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, chooser] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();

                              if (file == juce::File{})
                                  return;

                              if (processorRef.getCompEngine().exportComp (file))
                              {
                                  juce::AlertWindow::showMessageBoxAsync (
                                      juce::AlertWindow::InfoIcon,
                                      "Export complete",
                                      "Wrote:\n" + file.getFullPathName()
                                          + "\n\nDrag this WAV onto a Mixcraft audio track.");
                              }
                              else
                              {
                                  juce::AlertWindow::showMessageBoxAsync (
                                      juce::AlertWindow::WarningIcon,
                                      "Export failed",
                                      "Could not write the WAV file.");
                              }
                          });
}

void VocalCompAudioProcessorEditor::saveToMixcraft()
{
    if (! processorRef.hasMixcraftReturnFile())
    {
        juce::AlertWindow::showMessageBoxAsync (
            juce::AlertWindow::InfoIcon,
            "No Mixcraft file",
            "Open takes from Mixcraft with right-click -> Edit in external editor "
            "(choose Edit A Copy Of The Sound). "
            "The first file Mixcraft sends is where the finished comp is written back.");
        return;
    }

    if (processorRef.getCompEngine().getNumRegions() == 0)
    {
        juce::AlertWindow::showMessageBoxAsync (
            juce::AlertWindow::InfoIcon,
            "Nothing to save",
            "Swipe across one or more takes to build a comp first.");
        return;
    }

    const auto dest = processorRef.getMixcraftReturnFile();

    if (processorRef.saveCompToMixcraft())
    {
        juce::AlertWindow::showMessageBoxAsync (
            juce::AlertWindow::InfoIcon,
            "Saved for Mixcraft",
            "Wrote the assembled comp to:\n" + dest.getFullPathName()
                + "\n\nClose Vocal Comp so Mixcraft can reload that clip.");
    }
    else
    {
        juce::AlertWindow::showMessageBoxAsync (
            juce::AlertWindow::WarningIcon,
            "Save failed",
            "Could not write:\n" + dest.getFullPathName());
    }
}

bool VocalCompAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& path : files)
    {
        const juce::File f (path);
        const auto ext = f.getFileExtension().toLowerCase();

        if (ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".mp3")
            return true;
    }

    return false;
}

void VocalCompAudioProcessorEditor::filesDropped (const juce::StringArray& files, int, int)
{
    juce::Array<juce::File> arr;

    for (const auto& path : files)
        arr.add (juce::File (path));

    importFiles (arr);
}
