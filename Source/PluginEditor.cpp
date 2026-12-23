#include "PluginEditor.h"
#include "MixcraftBridge.h"

namespace
{
    constexpr int toolbarHeight = 36;
    constexpr int rulerHeight = 46;
    constexpr int transportHeight = 58;
    constexpr int statusHeight = 22;

    juce::String formatSongTime (double sec)
    {
        const int minutes = (int) (std::abs (sec) / 60.0);
        return juce::String (sec < 0.0 ? "-" : "") + juce::String (minutes) + ":"
             + juce::String::formatted ("%06.3f", std::abs (sec) - minutes * 60.0);
    }

    /** Accepts "83.5", "1:23.5", or "bar 17" / "b17" (needs a tempo). */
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
}

//==============================================================================
// Some effects hosts stop calling processBlock when the transport is stopped.
// Only open a separate output after the user selects it, never an input.
struct VocalCompAudioProcessorEditor::PreviewOutput final : juce::AudioSource
{
    explicit PreviewOutput (VocalCompAudioProcessor& p) : processor (p), resampler (this, false, 2) {}
    ~PreviewOutput() override
    {
        devices.removeAudioCallback (&player);
        player.setSource (nullptr);
        processor.usePreviewOutput (false);
    }

    bool start()
    {
        if (devices.initialiseWithDefaultDevices (0, 2).isNotEmpty()) return false;
        auto* device = devices.getCurrentAudioDevice();
        if (device == nullptr || device->getCurrentSampleRate() <= 0) return false;
        resampler.setResamplingRatio (processor.getCurrentSampleRate() / device->getCurrentSampleRate());
        processor.usePreviewOutput (true);
        player.setSource (&resampler);
        devices.addAudioCallback (&player);
        return true;
    }

    void prepareToPlay (int, double) override {}
    void releaseResources() override {}
    void getNextAudioBlock (const juce::AudioSourceChannelInfo& block) override
    {
        block.clearActiveBufferRegion();
        processor.renderPreviewBlock (*block.buffer, block.startSample, block.numSamples);
    }
    VocalCompAudioProcessor& processor;
    juce::AudioDeviceManager devices;
    juce::AudioSourcePlayer player;
    juce::ResamplingAudioSource resampler;
};

void VocalCompAudioProcessorEditor::updatePreviewOutput()
{
    const auto blocks = processorRef.getHostBlockCount();
    if (! processorRef.isPreviewPlaying() || blocks != lastBlock)
        stalledTicks = 0;
    else if (stalledTicks < 12)
        ++stalledTicks;
    lastBlock = blocks;
    if (! processorRef.isPreviewPlaying())
    {
        output.reset();
        if (processorRef.isHostPlaying()) useWindowsOutput = false;
    }
    const bool stalled = ! output && stalledTicks >= 12
                      && processorRef.wrapperType == juce::AudioProcessor::wrapperType_VST3;
    if (stalled && useWindowsOutput)
    {
        output = std::make_unique<PreviewOutput> (processorRef);
        if (! output->start())
        {
            output.reset();
            useWindowsOutput = false;
            processorRef.setPreviewPlaying (false);
            juce::AlertWindow::showMessageBoxAsync (juce::AlertWindow::WarningIcon, "Preview unavailable",
                "Could not open the Windows default output. Check its settings or use Mixcraft playback.");
        }
    }
    outputButton.setVisible (stalled && ! output);
    hintLabel.setVisible (! outputButton.isVisible());
}

VocalCompAudioProcessorEditor::VocalCompAudioProcessorEditor (VocalCompAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), compLane (p), backingLane (p)
{
    setLookAndFeel (&lookAndFeel);
    setSize (1180, 780);
    setResizable (true, true);
    setResizeLimits (960, 600, 2600, 1600);
    setWantsKeyboardFocus (true);

    hintLabel.setText ("Click to seek    Drag ruler to loop    Space play/stop    L loop    F fit    Esc clear loop",
                       juce::dontSendNotification);
    statusLabel.setJustificationType (juce::Justification::centredRight);

    for (auto* label : { &hintLabel, &statusLabel })
    {
        label->setColour (juce::Label::textColourId, juce::Colour (MixcraftStyle::textDim));
        label->setFont (MixcraftStyle::font (12.0f));
        addAndMakeVisible (label);
    }

    addTakeButton.setTooltip ("Import vocal takes");
    backingButton.setTooltip ("Load a backing mix (exported from your DAW with vocals muted)");

    for (auto* b : { &addTakeButton, &backingButton })
    {
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    addChildComponent (clearLoopButton);
    clearLoopButton.setWantsKeyboardFocus (false);
    clearLoopButton.setTooltip ("Clear the loop selection");
    clearLoopButton.onClick = [this]
    {
        processorRef.setLoopRange (0, 0);
        toggleLoop (false);
    };
    addAndMakeVisible (fitButton);
    fitButton.setTooltip ("Show the whole song (F)");
    fitButton.setWantsKeyboardFocus (false);
    fitButton.onClick = [this] { fitProject(); focusTransport(); };
    addChildComponent (outputButton);
    outputButton.setWantsKeyboardFocus (false);
    outputButton.onClick = [this] { useWindowsOutput = true; focusTransport(); };
    addAndMakeVisible (toolbar);
    addAndMakeVisible (transport);
    addAndMakeVisible (ruler);
    addAndMakeVisible (compLane);
    addAndMakeVisible (backingLane);
    addAndMakeVisible (laneViewport);
    laneViewport.setViewedComponent (&laneContainer, false);
    laneViewport.setScrollBarsShown (true, false);

    const auto saveTarget = processorRef.getSaveTarget();
    const bool insert = saveTarget == VocalCompAudioProcessor::SaveTarget::insert;
    toolbar.projectButton.setVisible (insert || saveTarget == VocalCompAudioProcessor::SaveTarget::none);
    toolbar.projectButton.setWantsKeyboardFocus (false);
    toolbar.projectButton.setMouseClickGrabsKeyboardFocus (false);
    if (insert) setResizeLimits (1080, 600, 2600, 1600);
    toolbar.resized();
    toolbar.projectButton.onClick = [this]
    {
        auto chooser = std::make_shared<juce::FileChooser> ("Choose your saved Mixcraft 9 project",
            juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Mixcraft Projects"),
            "*.mx9");
        juce::Component::SafePointer<VocalCompAudioProcessorEditor> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [safe, chooser] (const juce::FileChooser& fc)
            {
                if (safe != nullptr && fc.getResult().existsAsFile()) safe->pickMixcraftTracks (fc.getResult());
            });
    };

    toolbar.importButton.onClick = [this]
    {
        auto chooser = std::make_shared<juce::FileChooser> (
            "Import vocal takes",
            juce::File{},
            "*.wav;*.aif;*.aiff;*.flac;*.mp3");

        juce::Component::SafePointer<VocalCompAudioProcessorEditor> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode
                              | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                              [safe, chooser] (const juce::FileChooser& fc)
                              {
                                  if (safe != nullptr) safe->importFiles (fc.getResults());
                              });
    };

    addTakeButton.onClick = [this] { toolbar.importButton.triggerClick(); };
    backingButton.onClick = [this] { chooseBackingFile(); };
    toolbar.clearCompButton.onClick = [this] { processorRef.getCompEngine().clearRegions(); };
    toolbar.undoButton.onClick = [this] { processorRef.getCompEngine().undo(); };
    toolbar.redoButton.onClick = [this] { processorRef.getCompEngine().redo(); };
    toolbar.exportButton.onClick = [this] { exportComp(); };
    toolbar.saveDawButton.onClick = [this] { saveToDaw(); };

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

    toolbar.resetOffsetsButton.onClick = [this] { processorRef.getCompEngine().resetAllOffsets(); };
    transport.previewButton.onClick = [this] { togglePreview(); };
    transport.homeButton.onClick = [this] { moveCursorTo (0.0); };
    transport.endButton.onClick = [this] { moveCursorTo (getCompEndSeconds()); };

    transport.rewindButton.onClick = [this]
    {
        moveCursorTo ((double) processorRef.getPreviewPosition() / juce::jmax (1.0, processorRef.getCurrentSampleRate()) - 5.0);
    };

    transport.forwardButton.onClick = [this]
    {
        moveCursorTo ((double) processorRef.getPreviewPosition() / juce::jmax (1.0, processorRef.getCurrentSampleRate()) + 5.0);
    };

    transport.onTempoClicked = [this] { showSongPositionDialog(); };

    transport.loopButton.setToggleState (processorRef.isLoopEnabled(), juce::dontSendNotification);
    transport.loopButton.onClick = [this]
    {
        toggleLoop (transport.loopButton.getToggleState());
    };

    toolbar.snapButton.onClick = [this]
    {
        if (toolbar.snapButton.getToggleState() && ! processorRef.getCompEngine().hasTempo())
            showSongPositionDialog();
    };

    transport.crossfadeSlider.setValue (1000.0 * processorRef.getCompEngine().getCrossfadeSamples()
                                        / processorRef.getCurrentSampleRate(), juce::dontSendNotification);
    transport.crossfadeSlider.onValueChange = [this]
    {
        const double ms = transport.crossfadeSlider.getValue();
        const int samples = (int) std::llround (ms * 0.001 * processorRef.getCurrentSampleRate());
        processorRef.getCompEngine().setCrossfadeSamples (samples);
    };

    transport.zoomSlider.onValueChange = [this]
    {
        const double newSpan = transport.zoomSlider.getValue();
        const double center = viewStartSec + viewSpanSec * 0.5;
        viewSpanSec = newSpan;
        viewStartSec = juce::jmax (0.0, center - newSpan * 0.5);
        updateViewRange();
    };

    auto wheel = [this] (double anchorSec, const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        handleTimelineWheel (anchorSec, e, w);
    };

    ruler.setMouseCursor (juce::MouseCursor::IBeamCursor);
    ruler.onSeek = [this] (double sec) { moveCursorTo (sec); };
    backingLane.onSeek = ruler.onSeek;
    compLane.onSeek = [this] (int64_t s) { moveCursorTo ((double) s / processorRef.getCurrentSampleRate()); };

    ruler.onLoopRangeDragged = [this] (double a, double b)
    {
        const double sr = juce::jmax (1.0, processorRef.getCurrentSampleRate());
        setLoopRange ((int64_t) std::llround (a * sr), (int64_t) std::llround (b * sr), true);
    };

    ruler.snapSeconds = [this] (double sec)
    {
        const double sr = juce::jmax (1.0, processorRef.getCurrentSampleRate());
        return (double) snap ((int64_t) std::llround (sec * sr)) / sr;
    };

    ruler.onWheel = wheel;

    compLane.onLoopRegion = [this] (int regionIndex)
    {
        const auto r = processorRef.getCompEngine().getRegion (regionIndex);
        setLoopRange (r.startSample, r.endSample, true);
    };
    compLane.snapSample = [this] (int64_t s) { return snap (s); };
    compLane.onWheel = wheel;

    backingLane.onLoadClicked = [this] { chooseBackingFile(); };
    backingLane.onSetPositionClicked = [this] { showSongPositionDialog(); };
    backingLane.onWheel = wheel;

    lastArrangement = processorRef.getCompEngine().getBacking().arrangement;
    processorRef.getCompEngine().addListener (this);
    rebuildLanes();
    if (processorRef.getCompEngine().getBacking().arrangement.isValid())
        fitProject();
    pushTempoGrid();
    setUpHelp();
    resized();
    timerCallback();
    startTimerHz (30);

    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<VocalCompAudioProcessorEditor> (this)]
    {
        if (safe == nullptr)
            return;

        safe->focusTransport();

        if (safe->isShowing() && GuidedTour::isFirstRun ("vocalcomp"))
            safe->tour.start();
    });
}

VocalCompAudioProcessorEditor::~VocalCompAudioProcessorEditor()
{
    processorRef.setPreviewPlaying (false);
    output.reset();
    processorRef.getCompEngine().removeListener (this);
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void VocalCompAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (MixcraftStyle::window));

    // Empty space under the last take: header column stays window grey, the timeline stays lane grey
    auto below = laneViewport.getBounds().withTrimmedTop (laneContainer.getHeight());

    if (! below.isEmpty())
    {
        g.setColour (juce::Colour (MixcraftStyle::lane));
        g.fillRect (below.withTrimmedLeft (TakeLaneComponent::gutterWidth));
    }

    // Box above the track headers, beside the ruler
    auto rulerGutter = ruler.getBounds().withX (0).withWidth (TakeLaneComponent::gutterWidth);
    g.setColour (juce::Colour (MixcraftStyle::toolbar));
    g.fillRect (rulerGutter);

    g.setColour (juce::Colour (MixcraftStyle::separator));
    g.fillRect (0, toolbar.getBottom(), getWidth(), 2);
    g.fillRect (0, ruler.getBottom(), getWidth(), 2);
    g.fillRect (rulerGutter.getRight() - 2, rulerGutter.getY(), 2, rulerGutter.getHeight());

    // Status bar
    g.setColour (juce::Colour (MixcraftStyle::toolbar));
    g.fillRect (getLocalBounds().removeFromBottom (statusHeight));
    g.setColour (juce::Colour (MixcraftStyle::separator));
    g.fillRect (0, getHeight() - statusHeight, getWidth(), 1);
}

void VocalCompAudioProcessorEditor::resized()
{
    learnPanel.setBounds (getLocalBounds());
    tour.setBounds (getLocalBounds());

    auto area = getLocalBounds();

    auto toolbarRow = area.removeFromTop (toolbarHeight);
    toolbar.setBounds (toolbarRow);
    {
        auto right = toolbarRow.withTrimmedRight (CompToolbar::logoWidth).reduced (0, 6);
        right = right.removeFromRight (CompToolbar::rightReserved - CompToolbar::logoWidth);
        learnButton.setBounds (right.removeFromRight (70));
        right.removeFromRight (6);
        guideButton.setBounds (right.removeFromRight (70));
    }
    area.removeFromTop (2);

    auto status = area.removeFromBottom (statusHeight).reduced (8, 0);
    statusLabel.setBounds (status.removeFromRight (juce::jmin (520, status.getWidth() / 2)));
    hintLabel.setBounds (status);
    outputButton.setBounds (status.removeFromLeft (300));

    transport.setBounds (area.removeFromBottom (transportHeight));

    // Lanes inside the viewport lose the scrollbar width; keep the fixed lanes aligned with them
    const int scrollbar = laneViewport.getScrollBarThickness();

    auto rulerRow = area.removeFromTop (rulerHeight);
    {
        auto gutter = rulerRow.withWidth (TakeLaneComponent::gutterWidth).reduced (10, 11);
        addTakeButton.setBounds (gutter.removeFromLeft (68));
        gutter.removeFromLeft (6);
        backingButton.setBounds (gutter.removeFromLeft (76));
        clearLoopButton.setBounds (backingButton.getBounds());
        gutter.removeFromLeft (6);
        fitButton.setBounds (gutter);
    }
    ruler.setBounds (rulerRow.withTrimmedLeft (TakeLaneComponent::gutterWidth).withTrimmedRight (scrollbar));
    area.removeFromTop (2);

    compLane.setBounds (area.removeFromTop (TakeLaneComponent::laneHeight).withTrimmedRight (scrollbar));
    backingLane.setBounds (area.removeFromTop (BackingLaneComponent::laneHeight).withTrimmedRight (scrollbar));

    laneViewport.setBounds (area);
    layoutLanes();
    repaint();
}

void VocalCompAudioProcessorEditor::mouseDown (const juce::MouseEvent&)
{
    grabKeyboardFocus();
}

bool VocalCompAudioProcessorEditor::keyStateChanged (bool)
{
    if (! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::spaceKey)) spaceHeld = false;
    return false;
}

bool VocalCompAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    auto& engine = processorRef.getCompEngine();
    const auto mods = key.getModifiers();
    const auto code = key.getKeyCode();
    const auto lower = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) code);

    if (code == juce::KeyPress::spaceKey && ! mods.isAnyModifierKeyDown())
    {
        if (spaceHeld) return true;
        spaceHeld = juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::spaceKey);
        togglePreview();
        return true;
    }

    if (key == juce::KeyPress::F1Key)
    {
        learnPanel.open();
        return true;
    }

    if (mods.isCommandDown())
    {
        if (lower == 'z' && ! mods.isShiftDown()) { engine.undo(); return true; }
        if (lower == 'y' || (lower == 'z' && mods.isShiftDown())) { engine.redo(); return true; }
        return false;
    }

    if (mods.isAltDown()) return false;
    if (lower == 'l')
    {
        toggleLoop (! processorRef.isLoopEnabled());
        return true;
    }

    if (lower == 'f') { fitProject(); return true; }
    if (code == juce::KeyPress::escapeKey)
    {
        processorRef.setAuditionTake (-1);
        for (auto* lane : lanes) lane->refresh();
        processorRef.setLoopRange (0, 0);
        toggleLoop (false);
        return true;
    }
    if (code == juce::KeyPress::endKey) { moveCursorTo (getCompEndSeconds()); return true; }
    if (lower == 's' && ! mods.isAnyModifierKeyDown())
    {
        toolbar.snapButton.triggerClick();
        return true;
    }
    const auto editPos = processorRef.getEditPosition();
    if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey)
    {
        const bool next = code == juce::KeyPress::rightKey;
        int64_t destination = next ? engine.getPlaybackLengthSamples() : 0;
        for (const auto& r : engine.getRegions())
            for (auto edge : { r.startSample, r.endSample })
                if (next ? edge > editPos && edge < destination : edge < editPos && edge > destination)
                    destination = edge;
        moveCursorTo ((double) destination / processorRef.getCurrentSampleRate());
        return true;
    }

    if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey)
    {
        const int direction = code == juce::KeyPress::upKey ? -1 : 1;

        if (! engine.stepSelectedPart (direction))
        {
            engine.selectRegion (engine.getRegionIndexAt (editPos));
            engine.stepSelectedPart (direction);
        }
        return true;
    }

    const auto ch = code >= '1' && code <= '9' ? code : (int) key.getTextCharacter();

    if (ch >= '1' && ch <= '9')
    {
        engine.assignTakeAt (editPos, (int) (ch - '1'));
        return true;
    }

    if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)
    {
        engine.removeRegion (engine.getRegionIndexAt (editPos));
        return true;
    }

    if (code == juce::KeyPress::homeKey)
    {
        moveCursorTo (0);
        viewStartSec = 0.0;
        updateViewRange();
        return true;
    }

    return false;
}

//==============================================================================
void VocalCompAudioProcessorEditor::compChanged()
{
    auto& engine = processorRef.getCompEngine();
    juce::Array<juce::File> files;

    for (int i = 0; i < engine.getNumTakes(); ++i)
        files.add (engine.getTake (i)->file);

    // Rebuilding recreates thumbnails, so only do it when the take list itself changed
    const auto arrangement = engine.getBacking().arrangement;
    if (files != laneFiles || lastArrangement != arrangement)
    {
        lastArrangement = arrangement;
        rebuildLanes();
    }
    else
        for (auto* lane : lanes)
            lane->refresh();

    if (! juce::isPositiveAndBelow (processorRef.getAuditionTake(), engine.getNumTakes()))
        processorRef.setAuditionTake (-1);

    backingButton.setEnabled (! engine.getBacking().arrangement.isValid());
    backingLane.refresh();
    compLane.repaint();
    pushTempoGrid();
}

TempoGrid VocalCompAudioProcessorEditor::makeTempoGrid() const
{
    const auto& engine = processorRef.getCompEngine();
    TempoGrid grid;
    grid.bpm = engine.getBpm();
    grid.beatsPerBar = engine.getTimeSigNumerator();
    grid.songOffsetSec = (double) engine.getSongOffsetSamples() / juce::jmax (1.0, engine.getSampleRate());
    return grid;
}

void VocalCompAudioProcessorEditor::pushTempoGrid()
{
    const auto grid = makeTempoGrid();
    ruler.setTempoGrid (grid);
    compLane.setTempoGrid (grid);
    backingLane.setTempoGrid (grid);

    for (auto* lane : lanes)
        lane->setTempoGrid (grid);
}

int64_t VocalCompAudioProcessorEditor::snap (int64_t sample) const
{
    return toolbar.snapButton.getToggleState() ? processorRef.getCompEngine().snapToBeat (sample) : sample;
}

void VocalCompAudioProcessorEditor::togglePreview()
{
    if (! processorRef.isHostPlaying() && processorRef.getCompEngine().getPlaybackLengthSamples() > 0)
        processorRef.togglePreviewPlaying();
    syncPreviewButton();
    focusTransport();
}

void VocalCompAudioProcessorEditor::syncPreviewButton()
{
    transport.setPlaying (processorRef.isPreviewPlaying());
    transport.loopButton.setToggleState (processorRef.isLoopEnabled(), juce::dontSendNotification);
    const bool showClear = processorRef.getCompEngine().getBacking().arrangement.isValid() || processorRef.isLoopEnabled();
    backingButton.setVisible (! showClear);
    clearLoopButton.setVisible (showClear);
    clearLoopButton.setEnabled (processorRef.hasLoopRange());
}

void VocalCompAudioProcessorEditor::moveCursorTo (double seconds)
{
    const double sr = juce::jmax (1.0, processorRef.getCurrentSampleRate());
    const double target = juce::jlimit (0.0, juce::jmax (0.0, getCompEndSeconds()), seconds);
    const auto sample = (int64_t) std::llround (target * sr);
    if (processorRef.isLoopEnabled() && (sample < processorRef.getLoopStart() || sample >= processorRef.getLoopEnd()))
        toggleLoop (false);
    processorRef.setPreviewStartPosition (sample);
    if (! processorRef.isLoopEnabled())
    {
        auto& eng = processorRef.getCompEngine();
        const int index = eng.getRegionIndexAt (sample);
        if (index >= 0)
        {
            const auto r = eng.getRegion (index);
            processorRef.setLoopRange (r.startSample, r.endSample);
        }
    }

    if (target < viewStartSec || target > viewStartSec + viewSpanSec)
    {
        viewStartSec = juce::jmax (0.0, target - viewSpanSec * 0.1);
        updateViewRange();
    }

    syncPreviewButton();
    focusTransport();
}

double VocalCompAudioProcessorEditor::getCompEndSeconds() const
{
    const auto& engine = processorRef.getCompEngine();
    const double sr = juce::jmax (1.0, engine.getSampleRate());
    return (double) engine.getPlaybackLengthSamples() / sr;
}

void VocalCompAudioProcessorEditor::setLoopRange (int64_t start, int64_t end, bool enableLoop)
{
    focusTransport();
    if (! enableLoop && processorRef.isLoopEnabled()) return;
    end = juce::jmin (end, processorRef.getCompEngine().getPlaybackLengthSamples());
    if (end <= start) return;
    processorRef.setLoopRange (start, end);
    if (enableLoop) toggleLoop (true);
}

void VocalCompAudioProcessorEditor::focusTransport()
{
    if (isShowing())
    {
        if (auto* peer = getPeer()) peer->grabFocus();
        grabKeyboardFocus();
    }
}

void VocalCompAudioProcessorEditor::toggleLoop (bool enabled)
{
    if (enabled && ! processorRef.hasLoopRange())
    {
        auto& engine = processorRef.getCompEngine();
        const int index = engine.getRegionIndexAt (processorRef.getEditPosition());
        if (index >= 0)
        {
            const auto r = engine.getRegion (index);
            processorRef.setLoopRange (r.startSample, r.endSample);
        }
        else
            processorRef.setLoopRange (0, engine.getPlaybackLengthSamples());
    }
    enabled = enabled && processorRef.hasLoopRange();
    processorRef.setLoopEnabled (enabled);
    if (enabled) processorRef.setPreviewStartPosition (processorRef.getLoopStart());
    syncPreviewButton();
    focusTransport();
}

void VocalCompAudioProcessorEditor::timerCallback()
{
    const double sr = juce::jmax (1.0, processorRef.getCurrentSampleRate());
    if (! juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::spaceKey)) spaceHeld = false;
    updatePreviewOutput();
    double playSec = 0.0;

    // Standalone audio callbacks advance a synthetic sample clock even when idle.
    // Only follow the host playhead while the host is actually transporting.
    if (processorRef.isHostPlaying())
        playSec = (double) processorRef.getPlayheadSample() / sr;
    else
        playSec = (double) processorRef.getPreviewPosition() / sr;

    if (! ruler.isMouseButtonDown() && (processorRef.isHostPlaying() || processorRef.isPreviewPlaying()))
    {
        if (playSec > viewStartSec + viewSpanSec * 0.85)
            viewStartSec = juce::jmax (0.0, playSec - viewSpanSec * 0.15);
        else if (playSec < viewStartSec)
            viewStartSec = juce::jmax (0.0, playSec);
    }

    ruler.setPlayheadSeconds (playSec);
    ruler.setLoopRange ((double) processorRef.getLoopStart() / sr,
                        (double) processorRef.getLoopEnd() / sr,
                        processorRef.isLoopEnabled());
    compLane.setPlayheadSeconds (playSec);
    backingLane.setPlayheadSeconds (playSec);

    for (auto* lane : lanes)
        lane->setPlayheadSeconds (playSec);

    updateViewRange();

    auto& engine = processorRef.getCompEngine();
    const bool hasAudio = engine.getPlaybackLengthSamples() > 0;
    transport.previewButton.setEnabled (hasAudio && ! processorRef.isHostPlaying());
    transport.loopButton.setEnabled (hasAudio);
    toolbar.clearCompButton.setEnabled (engine.hasCompAudio());
    toolbar.autoAlignButton.setEnabled (engine.getNumTakes() > 1 && ! engine.getBacking().arrangement.isValid());
    fitButton.setEnabled (hasAudio);
    toolbar.exportButton.setEnabled (engine.hasCompAudio());
    toolbar.saveDawButton.setEnabled (engine.hasCompAudio());
    toolbar.undoButton.setEnabled (engine.canUndo());
    toolbar.redoButton.setEnabled (engine.canRedo());

    juce::String transportText = "idle";
    if (processorRef.isHostPlaying())
        transportText = "synced";
    else if (processorRef.isPreviewPlaying())
        transportText = processorRef.getAuditionTake() >= 0
                        ? "auditioning T" + juce::String (processorRef.getAuditionTake() + 1)
                        : juce::String ("preview");

    juce::String status = juce::String (engine.getNumTakes()) + " takes  |  "
                        + juce::String (engine.getNumRegions()) + " regions  |  "
                        + transportText;

    switch (processorRef.getSaveTarget())
    {
        case VocalCompAudioProcessor::SaveTarget::insert:
            status = (engine.hasCompAudio() ? "Comp live  |  " : "Input live  |  ") + status;
            break;
        case VocalCompAudioProcessor::SaveTarget::linkSession:
            status = "Link: " + processorRef.getSessionFile().getFileNameWithoutExtension() + "  |  " + status;
            break;
        case VocalCompAudioProcessor::SaveTarget::mixcraftExternalEditor:
            status = "Mixcraft linked  |  " + status;
            break;
        case VocalCompAudioProcessor::SaveTarget::none:
            break;
    }

    if (engine.getNumTakes() == 0 && toolbar.projectButton.isVisible())
        status = "Open MX9 or drop a saved Mixcraft project here";
    else if (processorRef.isHostPlaying())
        status = "Host playing   |   Stop the host to preview here";
    else if (processorRef.isLoopEnabled())
        status = "Loop  " + formatSongTime ((double) processorRef.getLoopStart() / sr) + " - "
               + formatSongTime ((double) processorRef.getLoopEnd() / sr) + "   |   " + transportText;
    statusLabel.setText (status, juce::dontSendNotification);
    transport.setDisplay (playSec + (double) engine.getSongOffsetSamples() / juce::jmax (1.0, engine.getSampleRate()),
                          engine.hasTempo() ? engine.getBpm() : 0.0,
                          engine.getTimeSigNumerator());
    syncPreviewButton();
}

void VocalCompAudioProcessorEditor::updateViewRange()
{
    const double end = viewStartSec + viewSpanSec;
    ruler.setVisibleRange (viewStartSec, end);
    compLane.setVisibleRange (viewStartSec, end);
    backingLane.setVisibleRange (viewStartSec, end);

    for (auto* lane : lanes)
        lane->setVisibleRange (viewStartSec, end);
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

    const double minSpan = transport.zoomSlider.getMinimum();
    const double maxSpan = transport.zoomSlider.getMaximum();
    const double oldSpan = juce::jmax (0.01, viewSpanSec);

    // Scroll up / away => zoom in (smaller span), keep time under cursor fixed
    const double factor = std::exp ((double) -wheelDeltaY * 0.45);
    const double newSpan = juce::jlimit (minSpan, maxSpan, oldSpan * factor);

    if (std::abs (newSpan - oldSpan) < 1.0e-6)
        return;

    const double fraction = juce::jlimit (0.0, 1.0, (anchorSec - viewStartSec) / oldSpan);
    viewSpanSec = newSpan;
    viewStartSec = juce::jmax (0.0, anchorSec - fraction * newSpan);

    transport.zoomSlider.setValue (viewSpanSec, juce::dontSendNotification);
    updateViewRange();
}

void VocalCompAudioProcessorEditor::rebuildLanes()
{
    lanes.clear();
    laneContainer.removeAllChildren();
    laneFiles.clear();

    const int n = processorRef.getCompEngine().getNumTakes();
    const auto grid = makeTempoGrid();

    for (int i = 0; i < n; ++i)
    {
        laneFiles.add (processorRef.getCompEngine().getTake (i)->file);

        auto* lane = lanes.add (new TakeLaneComponent (processorRef, i));
        laneContainer.addAndMakeVisible (lane);
        lane->setVisibleRange (viewStartSec, viewStartSec + viewSpanSec);
        lane->setTempoGrid (grid);

        lane->onDeleteClicked = [safe = juce::Component::SafePointer<VocalCompAudioProcessorEditor> (this), i]
        {
            // The lane is destroyed by the resulting rebuild, so don't do it inside its own click handler
            juce::MessageManager::callAsync ([safe, i]
            {
                if (safe != nullptr)
                {
                    auto& p = safe->processorRef;
                    const int solo = p.getAuditionTake();
                    if (solo >= i) p.setAuditionTake (solo == i ? -1 : solo - 1);
                    p.getCompEngine().removeTake (i);
                }
            });
        };
        lane->onColourClicked = [this, i] { cycleTakeColour (i); };
        lane->onMuteToggled = [this] { repaint(); };
        lane->onAuditionToggled = [this]
        {
            for (auto* l : lanes)
                l->refresh();
        };
        lane->onSeek = compLane.onSeek;
        lane->onSwiped = [this] (int64_t a, int64_t b) { setLoopRange (a, b, false); };
        lane->snapSample = [this] (int64_t s) { return snap (s); };
        lane->onWheel = [this] (double anchorSec, const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
        {
            handleTimelineWheel (anchorSec, e, wheel);
        };
        lane->refreshOffsetLabel();
    }

    layoutLanes();
}

void VocalCompAudioProcessorEditor::layoutLanes()
{
    // Always reserve the scrollbar so take lanes share the ruler's time axis
    const int width = juce::jmax (laneViewport.getWidth() - laneViewport.getScrollBarThickness(), 600);
    const int n = lanes.size();

    const int laneHeight = TakeLaneComponent::laneHeight;

    laneContainer.setSize (width, n * laneHeight);

    for (int i = 0; i < n; ++i)
        lanes[i]->setBounds (0, i * laneHeight, width, laneHeight);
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

void VocalCompAudioProcessorEditor::fitProject()
{
    viewStartSec = 0;
    const auto& engine = processorRef.getCompEngine();
    if (engine.getPlaybackLengthSamples() <= 0) return;
    const double span = 1.02 * getCompEndSeconds();
    transport.zoomSlider.setRange (0.25, juce::jmax (600.0, std::ceil (span)), 0.01);
    transport.zoomSlider.setSkewFactorFromMidPoint (20.0);
    transport.zoomSlider.setValue (span, juce::dontSendNotification);
    viewSpanSec = transport.zoomSlider.getValue();
    updateViewRange();
    backingButton.setEnabled (! engine.getBacking().arrangement.isValid());
}

void VocalCompAudioProcessorEditor::pickMixcraftTracks (const juce::File& file)
{
    auto clips = MixcraftProject::readClips (file);
    juce::Array<int> ids;
    juce::StringArray names;
    int vocal = 0, music = -1, most = 0;
    for (const auto& c : clips)
    {
        if (ids.contains (c.track)) continue;
        const int index = ids.size();
        ids.add (c.track);
        juce::Array<int> occupied;
        for (const auto& other : clips)
            if (other.track == c.track) occupied.addIfNotAlreadyThere (other.lane);
        names.add (juce::String (c.track) + "  " + c.trackName + "  (" + juce::String (occupied.size())
                   + (occupied.size() == 1 ? " lane)" : " lanes)"));
        if (most < 2 && occupied.size() > most)
        {
            most = occupied.size();
            vocal = index;
        }
        if (music < 0 && occupied.size() == 1) music = index;
    }
    if (ids.size() < 2)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::AlertWindow::WarningIcon, "Two tracks needed",
            "Save the Mixcraft 9 project with backing and vocals on separate audio tracks, then reopen it here.");
        return;
    }
    if (music < 0 || music == vocal) music = vocal == 0 ? 1 : 0;
    auto* w = new juce::AlertWindow (file.getFileName(), "Import all occupied vocal lanes from the saved project. "
        "This replaces the current edit in this plug-in. The original clips stay in Mixcraft.",
        juce::MessageBoxIconType::NoIcon);
    w->addComboBox ("vocals", names, "Vocal takes");
    w->addComboBox ("music", names, "Backing (preview only)");
    w->getComboBoxComponent ("vocals")->setSelectedItemIndex (vocal);
    w->getComboBoxComponent ("music")->setSelectedItemIndex (music);
    w->addButton ("Load lanes", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<VocalCompAudioProcessorEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, ids, clips] (int answer)
    {
        if (! answer || safe == nullptr) return;
        const auto result = safe->processorRef.openMixcraftTracks (clips,
            ids[w->getComboBoxComponent ("vocals")->getSelectedItemIndex()],
            ids[w->getComboBoxComponent ("music")->getSelectedItemIndex()]);
        if (result.failed())
            juce::AlertWindow::showMessageBoxAsync (juce::AlertWindow::WarningIcon, "Import failed", result.getErrorMessage());
        else
        {
            safe->fitProject();
            safe->focusTransport();
        }
    }), true);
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

    if (imported > 0 && ! processorRef.getCompEngine().getBacking().arrangement.isValid())
        processorRef.getCompEngine().applyTimestampAlignment();

    if (imported == 0 && ! files.isEmpty())
    {
        juce::AlertWindow::showMessageBoxAsync (
            juce::AlertWindow::WarningIcon,
            "Import failed",
            "Could not read the selected audio files.");
    }
}

void VocalCompAudioProcessorEditor::chooseBackingFile()
{
    if (processorRef.getCompEngine().getBacking().arrangement.isValid()) return;
    auto chooser = std::make_shared<juce::FileChooser> (
        "Load backing mix (exported from your DAW with vocals muted)",
        processorRef.getCompEngine().getBacking().file,
        "*.wav;*.aif;*.aiff;*.flac;*.mp3");

    juce::Component::SafePointer<VocalCompAudioProcessorEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe, chooser] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();

                              if (safe == nullptr || file == juce::File{})
                                  return;

                              const double sr = safe->processorRef.getCurrentSampleRate() > 0.0
                                                  ? safe->processorRef.getCurrentSampleRate() : 44100.0;

                              if (! safe->processorRef.getCompEngine().loadBacking (file, sr))
                              {
                                  juce::AlertWindow::showMessageBoxAsync (juce::AlertWindow::WarningIcon,
                                                                          "Backing failed",
                                                                          "Could not read:\n" + file.getFullPathName());
                                  return;
                              }

                              safe->processorRef.persistSession();
                          });
}

void VocalCompAudioProcessorEditor::showSongPositionDialog()
{
    auto& engine = processorRef.getCompEngine();
    const double sr = juce::jmax (1.0, engine.getSampleRate());

    auto* w = new juce::AlertWindow ("Song position & tempo",
                                     "Where do the takes start in the song? Use the clip's start time from "
                                     "the DAW (m:ss.sss, seconds, or \"bar 17\" once a tempo is set). "
                                     "The backing mix is assumed to start at song time 0.",
                                     juce::MessageBoxIconType::NoIcon);

    w->addTextEditor ("start", formatSongTime ((double) engine.getSongOffsetSamples() / sr), "Takes start at");
    if (engine.getBacking().arrangement.isValid()) w->getTextEditor ("start")->setReadOnly (true);
    w->addTextEditor ("bpm", engine.hasTempo() ? juce::String (engine.getBpm(), 2) : juce::String ("0"),
                      "Tempo (BPM, 0 = no grid)");
    w->addTextEditor ("beats", juce::String (engine.getTimeSigNumerator()), "Beats per bar");
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<VocalCompAudioProcessorEditor> safe (this);

    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int result)
    {
        if (safe == nullptr)
            return;

        if (result == 1)
        {
            auto& eng = safe->processorRef.getCompEngine();
            const double bpm = w->getTextEditorContents ("bpm").getDoubleValue();
            const int beats = juce::jmax (1, w->getTextEditorContents ("beats").getIntValue());
            eng.setTempo (bpm, beats);

            if (auto start = parseSongTime (w->getTextEditorContents ("start"), eng.getBpm(), beats))
                eng.setSongOffsetSamples ((int64_t) std::llround (*start * juce::jmax (1.0, eng.getSampleRate())));

            safe->processorRef.persistSession();
        }

        if (! safe->processorRef.getCompEngine().hasTempo())
            safe->toolbar.snapButton.setToggleState (false, juce::sendNotificationSync);
    }), true);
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

    juce::Component::SafePointer<VocalCompAudioProcessorEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode
                          | juce::FileBrowserComponent::canSelectFiles
                          | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe, chooser] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();

                              if (safe == nullptr || file == juce::File{})
                                  return;

                              // Pad back to song start so the file lines up when dropped at 0:00
                              auto& engine = safe->processorRef.getCompEngine();

                              if (engine.exportComp (file, -engine.getSongOffsetSamples()))
                              {
                                  juce::AlertWindow::showMessageBoxAsync (
                                      juce::AlertWindow::InfoIcon,
                                      "Export complete",
                                      "Wrote:\n" + file.getFullPathName()
                                          + "\n\nThe file starts at song time 0 - drop it at the very "
                                            "start of a Mixcraft audio track and it will be in time.");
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

void VocalCompAudioProcessorEditor::saveToDaw()
{
    if (processorRef.getCompEngine().getNumRegions() == 0)
    {
        juce::AlertWindow::showMessageBoxAsync (
            juce::AlertWindow::InfoIcon,
            "Nothing to save",
            "Swipe across one or more takes to build a comp first.");
        return;
    }

    switch (processorRef.getSaveTarget())
    {
        case VocalCompAudioProcessor::SaveTarget::insert:
            processorRef.setPreviewPlaying (false);
            processorRef.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true));
            juce::AlertWindow::showMessageBoxAsync (juce::AlertWindow::InfoIcon, "Comp live on this track",
                "Play in Mixcraft to hear the comp. Save the Mixcraft project (Ctrl+S) to keep this edit. "
                "Bypass Vocal Comp to hear the original lanes.");
            return;
        case VocalCompAudioProcessor::SaveTarget::linkSession:
        {
            const auto dest = processorRef.getSessionReturnFile();

            if (processorRef.saveCompToSession())
                juce::AlertWindow::showMessageBoxAsync (
                    juce::AlertWindow::InfoIcon,
                    "Sent to DAW",
                    "Vocal Comp Link in your DAW will pick up the comp in a moment:\n"
                        + dest.getFullPathName()
                        + "\n\nPlay it in sync from the Link plug-in, or drag it from Link onto a track at 0:00.");
            else
                juce::AlertWindow::showMessageBoxAsync (juce::AlertWindow::WarningIcon, "Save failed",
                                                        "Could not write:\n" + dest.getFullPathName());
            return;
        }

        case VocalCompAudioProcessor::SaveTarget::mixcraftExternalEditor:
        {
            const auto dest = processorRef.getMixcraftReturnFile();

            if (processorRef.saveCompToMixcraft())
                juce::AlertWindow::showMessageBoxAsync (
                    juce::AlertWindow::InfoIcon,
                    "Saved for Mixcraft",
                    "Wrote the assembled comp to:\n" + dest.getFullPathName()
                        + "\n\nClose Vocal Comp so Mixcraft can reload that clip.");
            else
                juce::AlertWindow::showMessageBoxAsync (juce::AlertWindow::WarningIcon, "Save failed",
                                                        "Could not write:\n" + dest.getFullPathName());
            return;
        }

        case VocalCompAudioProcessor::SaveTarget::none:
            break;
    }

    juce::AlertWindow::showMessageBoxAsync (
        juce::AlertWindow::InfoIcon,
        "No DAW link",
        "Open takes from the Vocal Comp Link plug-in in your DAW, or from Mixcraft with "
        "right-click -> Edit in external editor (Edit A Copy Of The Sound).\n\n"
        "Otherwise use Export WAV - it is padded to song start so it drops in at 0:00.");
}

bool VocalCompAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    if (files.size() == 1 && toolbar.projectButton.isVisible() && files[0].endsWithIgnoreCase (".mx9"))
        return true;
    for (const auto& path : files)
        if (MixcraftBridge::isAudioFile (juce::File (path)))
            return true;

    return false;
}

void VocalCompAudioProcessorEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    if (files.size() == 1 && toolbar.projectButton.isVisible() && files[0].endsWithIgnoreCase (".mx9"))
    {
        pickMixcraftTracks (juce::File (files[0]));
        return;
    }
    juce::Array<juce::File> arr;

    for (const auto& path : files)
        arr.add (juce::File (path));

    // Dropping a single file on the backing lane loads it as the backing track
    if (arr.size() == 1 && backingLane.getBounds().contains (x, y))
    {
        const double sr = processorRef.getCurrentSampleRate() > 0.0 ? processorRef.getCurrentSampleRate() : 44100.0;
        if (processorRef.getCompEngine().getBacking().arrangement.isValid()) return;
        processorRef.getCompEngine().loadBacking (arr.getFirst(), sr);
        processorRef.persistSession();
        return;
    }

    importFiles (arr);
}
