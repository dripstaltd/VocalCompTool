#include "AraEditor.h"

#include <ARA_Library/Utilities/ARATimelineConversion.h>

namespace
{
    constexpr int laneHeight = 84;
    constexpr int rulerHeight = 30;
    constexpr int compHeight = 50;
    constexpr double minZoom = 4.0, maxZoom = 600.0;
    constexpr double preRollSeconds = 1.0;
    constexpr juce::uint32 followPauseMs = 3000, toastMs = 3500;

    const juce::String defaultHint ("Click a take to use it.  Drag across a take to pick any part.  "
                                    "Double-click to hear it.  Space: play.");

    /** Runs fn (tempoConverter, barSignaturesConverter) when the DAW provides a tempo map. */
    template <typename Fn>
    bool withTempoMap (juce::ARAMusicalContext* context, Fn&& fn)
    {
        if (context == nullptr)
            return false;

        const ARA::PlugIn::HostContentReader<ARA::kARAContentTypeTempoEntries> tempoReader (context);
        const ARA::PlugIn::HostContentReader<ARA::kARAContentTypeBarSignatures> barReader (context);

        if (! tempoReader || ! barReader)
            return false;

        const ARA::TempoConverter<decltype (tempoReader)> tempo (tempoReader);
        const ARA::BarSignaturesConverter<decltype (barReader)> bars (barReader);
        fn (tempo, bars);
        return true;
    }
}

//==============================================================================
VocalCompAraEditor::VocalCompAraEditor (VocalCompAraProcessor& p)
    : AudioProcessorEditor (&p),
      AudioProcessorEditorARAExtension (&p),
      processorRef (p)
{
    setLookAndFeel (&lookAndFeel);

    if (auto* editorView = getARAEditorView())
    {
        controller = VocalCompDocumentController::get (editorView->getDocumentController());
        document = controller->getDocument();
        controller->addChangeListener (this);
        document->addListener (this);
        lastEditCount = controller->getEditCount();
    }

    titleLabel.setText ("Vocal Comp ARA", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    hintLabel.setFont (juce::FontOptions (13.5f));
    statusLabel.setJustificationType (juce::Justification::centredRight);
    statusLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.6f));
    crossfadeLabel.setText ("Crossfade", juce::dontSendNotification);
    zoomLabel.setText ("Zoom", juce::dontSendNotification);

    for (auto* l : { &titleLabel, &hintLabel, &statusLabel, &crossfadeLabel, &zoomLabel })
        addAndMakeVisible (l);

    playButton.setColour (juce::TextButton::buttonColourId, juce::Colour (VocLookAndFeel::accent));
    playButton.setTooltip ("Play or stop the song in your DAW (Space)");
    playButton.onClick = [this] { if (controller != nullptr) controller->requestPlay (! isHostPlaying()); };

    loopButton.setClickingTogglesState (false);
    loopButton.setTooltip ("Play the bit under the white line over and over, so you can try takes for it (L)");
    loopButton.onClick = [this] { toggleLoopAt (getPlayheadTime()); };

    undoButton.onClick = [this] { if (controller != nullptr) controller->undo(); };
    redoButton.onClick = [this] { if (controller != nullptr) controller->redo(); };

    resetButton.setTooltip ("Start again: the top take plays everywhere it has singing (you can Undo this)");
    resetButton.onClick = [this] { if (controller != nullptr) controller->resetComp(); };

    fitButton.setTooltip ("Show all of your takes (F)");
    fitButton.onClick = [this] { fitToTakes(); };

    snapButton.setClickingTogglesState (true);
    snapButton.setToggleState (true, juce::dontSendNotification);
    snapButton.setTooltip ("Snap swipes and joins to the beats of your song (hold Alt to bypass)");
    snapButton.onClick = [this] { repaintTimeline(); };

    crossfadeSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    crossfadeSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
    crossfadeSlider.setRange (0.0, 100.0, 1.0);
    crossfadeSlider.setTextValueSuffix (" ms");
    crossfadeSlider.setDoubleClickReturnValue (true, 10.0);
    crossfadeSlider.setTooltip ("How smoothly one take blends into the next (double-click for 10 ms)");
    crossfadeSlider.setValue (controller != nullptr ? controller->getCrossfadeMs() : 10.0, juce::dontSendNotification);
    crossfadeSlider.onValueChange = [this] { if (controller != nullptr) controller->setCrossfadeMs ((float) crossfadeSlider.getValue()); };

    zoomSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    zoomSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    zoomSlider.setRange (minZoom, maxZoom);
    zoomSlider.setSkewFactorFromMidPoint (50.0);
    zoomSlider.setValue (view.pxPerSec, juce::dontSendNotification);
    zoomSlider.setTooltip ("Zoom in and out (or Ctrl + mouse wheel, or + and -)");
    zoomSlider.onValueChange = [this]
    {
        const float centre = (float) getWaveWidth() * 0.5f;
        setZoom (zoomSlider.getValue(), view.timeFor (centre), centre);
    };

    guideButton.setTooltip ("Step-by-step tour of this window");
    learnButton.setTooltip ("Easy lessons (F1)");

    // Keys belong to the editor: a focused button would otherwise eat Space and the arrows.
    for (auto* c : std::initializer_list<juce::Component*> { &playButton, &loopButton, &undoButton, &redoButton, &resetButton,
                                                             &fitButton, &snapButton, &crossfadeSlider, &zoomSlider,
                                                             &guideButton, &learnButton, &laneViewport, &hScroll })
    {
        c->setWantsKeyboardFocus (false);
        c->setMouseClickGrabsKeyboardFocus (false);
    }

    for (auto* c : std::initializer_list<juce::Component*> { &playButton, &loopButton, &undoButton, &redoButton, &resetButton,
                                                             &fitButton, &snapButton, &crossfadeSlider, &zoomSlider,
                                                             &ruler, &compStrip, &laneViewport, &hScroll })
        addAndMakeVisible (c);

    laneViewport.setViewedComponent (&laneHolder, false);
    laneViewport.setScrollBarsShown (true, false);
    hScroll.setAutoHide (false);
    hScroll.addListener (this);
    addAndMakeVisible (playhead);

    addAndMakeVisible (guideButton);
    addAndMakeVisible (learnButton);

    setUpHelp();

    const bool araActive = controller != nullptr;

    for (auto* c : std::initializer_list<juce::Component*> { &hintLabel, &statusLabel, &crossfadeLabel, &zoomLabel, &playButton,
                                                             &loopButton, &undoButton, &redoButton, &resetButton, &fitButton,
                                                             &snapButton, &crossfadeSlider, &zoomSlider, &ruler, &compStrip,
                                                             &laneViewport, &hScroll, &playhead, &guideButton })
        c->setVisible (araActive);

    // ARA hosts expect resizable editors.
    setResizable (true, true);
    setResizeLimits (900, 460, 4000, 2400);
    setSize (1080, 620);
    setWantsKeyboardFocus (true);

    rebuildLanes();
    refreshState();
    updateHint();
    startTimerHz (30);

    if (araActive)
    {
        juce::Component::SafePointer<VocalCompAraEditor> safe (this);
        juce::MessageManager::callAsync ([safe]
        {
            if (safe == nullptr)
                return;

            if (safe->isShowing())
                safe->grabKeyboardFocus();

            if (GuidedTour::isFirstRun ("ara"))
                safe->tour.start();
        });
    }
}

VocalCompAraEditor::~VocalCompAraEditor()
{
    if (controller != nullptr)
        controller->removeChangeListener (this);

    if (document != nullptr)
        document->removeListener (this);

    hScroll.removeListener (this);
    setLookAndFeel (nullptr);
}

//==============================================================================
void VocalCompAraEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (VocLookAndFeel::bgDeep));

    if (controller != nullptr)
    {
        if (lanes.isEmpty())
        {
            g.setColour (juce::Colours::white.withAlpha (0.6f));
            g.setFont (juce::FontOptions (15.0f));
            g.drawFittedText ("No takes yet.\n\nAdd Vocal Comp ARA to each track that has a singing take, "
                              "as the first effect on the track.\nThe takes show up here by themselves.",
                              laneViewport.getBounds().reduced (40), juce::Justification::centred, 6);
        }

        return;
    }

    auto area = getLocalBounds().withTrimmedTop (60).reduced (60, 30);
    g.setColour (juce::Colour (VocLookAndFeel::bgSurface));
    g.fillRoundedRectangle (area.toFloat(), 12.0f);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("This plug-in needs ARA", area.removeFromTop (70).reduced (28, 0), juce::Justification::bottomLeft);

    g.setColour (juce::Colours::white.withAlpha (0.75f));
    g.setFont (juce::FontOptions (15.0f));
    g.drawFittedText ("ARA lets Vocal Comp read your takes straight from the DAW, so you never export files.\n\n"
                      "1.  Your DAW must support ARA 2 (Mixcraft 9 and newer, Studio One, Cubase, Logic, REAPER...).\n"
                      "2.  Put Vocal Comp ARA on each take track as the FIRST effect.\n"
                      "3.  If your DAW asks, choose to open it as an ARA extension (like Melodyne).\n\n"
                      "Right now the DAW loaded it as a normal effect, so it just lets the sound through.\n"
                      "Click Learn for easy steps.",
                      area.reduced (28, 16), juce::Justification::topLeft, 12);
}

void VocalCompAraEditor::resized()
{
    auto r = getLocalBounds();

    auto top = r.removeFromTop (50).reduced (14, 10);
    learnButton.setBounds (top.removeFromRight (76));
    top.removeFromRight (8);
    guideButton.setBounds (top.removeFromRight (76));
    top.removeFromRight (12);
    titleLabel.setBounds (top.removeFromLeft (170));
    hintLabel.setBounds (top);

    auto tools = r.removeFromTop (40).reduced (14, 5);
    auto place = [&tools] (juce::Component& c, int width, int gapAfter)
    {
        c.setBounds (tools.removeFromLeft (width));
        tools.removeFromLeft (gapAfter);
    };

    resetButton.setBounds (tools.removeFromRight (96));
    tools.removeFromRight (8);
    place (playButton, 64, 6);
    place (loopButton, 58, 12);
    place (undoButton, 56, 6);
    place (redoButton, 56, 12);
    place (fitButton, 46, 6);
    place (snapButton, 56, 16);
    place (crossfadeLabel, 66, 0);
    place (crossfadeSlider, 130, 12);
    place (zoomLabel, 40, 0);
    place (zoomSlider, 110, 8);
    statusLabel.setBounds (tools);

    r = r.reduced (14, 0).withTrimmedBottom (10);
    const int scrollbarThickness = laneViewport.getScrollBarThickness();

    hScroll.setBounds (r.removeFromBottom (14).withTrimmedLeft (headerWidth).withTrimmedRight (scrollbarThickness));
    r.removeFromBottom (2);
    ruler.setBounds (r.removeFromTop (rulerHeight).withTrimmedRight (scrollbarThickness));
    compStrip.setBounds (r.removeFromTop (compHeight).withTrimmedRight (scrollbarThickness));
    r.removeFromTop (4);
    laneViewport.setBounds (r);

    const int laneWidth = laneViewport.getWidth() - scrollbarThickness;
    laneHolder.setSize (laneWidth, juce::jmax (1, lanes.size() * laneHeight));

    for (int i = 0; i < lanes.size(); ++i)
        lanes[i]->setBounds (0, i * laneHeight, laneWidth, laneHeight);

    playhead.setBounds (juce::Rectangle<int>::leftTopRightBottom (ruler.getX() + headerWidth, ruler.getY(),
                                                                  ruler.getRight(), laneViewport.getBottom()));

    learnPanel.setBounds (getLocalBounds());
    tour.setBounds (getLocalBounds());

    updateScrollBar();
}

int VocalCompAraEditor::getWaveWidth() const
{
    return juce::jmax (1, ruler.getWidth() - headerWidth);
}

void VocalCompAraEditor::mouseDown (const juce::MouseEvent&)
{
    grabKeyboardFocus();
}

//==============================================================================
double VocalCompAraEditor::getPlayheadTime() const noexcept
{
    const double host = processorRef.playHeadState.timeInSeconds.load();

    if (clickedTime >= 0.0 && ! isHostPlaying() && juce::exactlyEqual (host, hostTimeAtClick))
        return clickedTime;

    return host;
}

void VocalCompAraEditor::setPosition (double songTime)
{
    songTime = juce::jmax (0.0, songTime);

    if (controller != nullptr)
        controller->requestPosition (songTime);

    clickedTime = songTime;
    hostTimeAtClick = processorRef.playHeadState.timeInSeconds.load();
    playhead.update();
}

void VocalCompAraEditor::playFrom (double songTime)
{
    if (controller == nullptr)
        return;

    setPosition (songTime - preRollSeconds);
    controller->requestPlay (true);

    if (! controller->hasHostTransport())
        showToast ("Your DAW doesn't let plug-ins press Play. Press Play in your DAW.");
}

void VocalCompAraEditor::toggleLoopAt (double songTime)
{
    if (controller == nullptr)
        return;

    if (loopRange.has_value())
    {
        loopRange.reset();
        controller->requestLoopOff();
        showToast ("Loop off.");
        ruler.repaint();
        return;
    }

    if (! controller->hasHostTransport())
    {
        showToast ("Your DAW doesn't let plug-ins set a loop. Set the loop in your DAW instead.");
        return;
    }

    const auto segments = controller->getCompSegments();
    const auto index = vcara::segmentAt (segments, songTime);
    const vcara::Span span = index >= 0 ? segments[(size_t) index].span : vcara::Span { songTime, songTime + 4.0 };

    loopRange = span;
    controller->requestLoop (span);
    setPosition (span.start);
    controller->requestPlay (true);
    showToast ("Looping " + formatSongSpan (span) + ". Press 1-9 or Up/Down to try takes. L stops the loop.");
    ruler.repaint();
}

//==============================================================================
void VocalCompAraEditor::setHoverHint (const juce::String& text)
{
    if (hoverHint != text)
    {
        hoverHint = text;
        updateHint();
    }
}

void VocalCompAraEditor::showToast (const juce::String& text)
{
    toast = text;
    toastUntil = juce::Time::getMillisecondCounter() + toastMs;
    updateHint();
}

void VocalCompAraEditor::updateHint()
{
    const bool showingToast = toast.isNotEmpty() && juce::Time::getMillisecondCounter() < toastUntil;
    const auto text = showingToast ? toast : (hoverHint.isNotEmpty() ? hoverHint : defaultHint);

    if (hintLabel.getText() != text)
        hintLabel.setText (text, juce::dontSendNotification);

    hintLabel.setColour (juce::Label::textColourId, showingToast ? juce::Colour (0xffffd54f)
                                                                 : juce::Colours::white.withAlpha (hoverHint.isNotEmpty() ? 0.85f : 0.5f));
}

//==============================================================================
bool VocalCompAraEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::F1Key)
    {
        learnPanel.open();
        return true;
    }

    if (controller == nullptr)
        return false;

    const auto mods = key.getModifiers();
    const int code = key.getKeyCode();
    const double t = getPlayheadTime();

    if (key == juce::KeyPress::spaceKey)
    {
        controller->requestPlay (! isHostPlaying());
        return true;
    }

    if (mods.isCommandDown() && (code == 'Z' || code == 'z'))
    {
        if (mods.isShiftDown())
            controller->redo();
        else
            controller->undo();

        return true;
    }

    if (mods.isCommandDown() && (code == 'Y' || code == 'y'))
    {
        controller->redo();
        return true;
    }

    if (mods.isCommandDown() || mods.isAltDown())
        return false;

    if (code >= '1' && code <= '9')
    {
        const int take = code - '1';
        const auto takes = controller->getTakes();

        if (take >= (int) takes.size())
        {
            showToast ("There is no Take " + juce::String (take + 1) + ".");
            return true;
        }

        if (mods.isShiftDown())
        {
            auto* sequence = takes[(size_t) take];
            controller->setAudition (controller->getAudition() == sequence ? nullptr : sequence);
            showToast (controller->getAudition() != nullptr ? "Solo: only Take " + juce::String (take + 1) + " plays. Esc stops solo."
                                                            : juce::String ("Solo off: you hear the comp again."));
            return true;
        }

        if (! controller->takeHasAudioAt (*takes[(size_t) take], t))
            showToast ("Take " + juce::String (take + 1) + " has no singing at " + formatSongTime (t) + ".");
        else if (! controller->assignTakeAt (take, t))
            showToast ("Take " + juce::String (take + 1) + " already plays here.");

        return true;
    }

    if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
    {
        if (! controller->cycleTakeAt (t, key == juce::KeyPress::upKey ? -1 : 1))
            showToast ("No other take has singing at " + formatSongTime (t) + ".");

        return true;
    }

    if (key == juce::KeyPress::leftKey || key == juce::KeyPress::rightKey)
    {
        const int direction = key == juce::KeyPress::rightKey ? 1 : -1;
        const auto segments = controller->getCompSegments();
        setPosition (vcara::nextEdge (segments, t, direction, direction > 0 ? t : 0.0));
        return true;
    }

    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
    {
        if (! controller->silenceBitAt (t))
            showToast ("Nothing plays at " + formatSongTime (t) + ".");

        return true;
    }

    if (code == 'L' || code == 'l')
    {
        toggleLoopAt (t);
        return true;
    }

    if (code == 'F' || code == 'f')
    {
        fitToTakes();
        return true;
    }

    if (code == '=' || code == '+' || code == '-' || code == '_')
    {
        const float x = juce::jlimit (0.0f, (float) getWaveWidth(), view.xFor (t));
        setZoom (view.pxPerSec * (code == '-' || code == '_' ? 1.0 / 1.5 : 1.5), view.timeFor (x), x);
        return true;
    }

    if (key == juce::KeyPress::homeKey)
    {
        setPosition (0.0);
        return true;
    }

    if (key == juce::KeyPress::escapeKey)
    {
        if (controller->getAudition() != nullptr)
            controller->setAudition (nullptr);
        else if (loopRange.has_value())
            toggleLoopAt (t);

        return true;
    }

    return false;
}

bool VocalCompAraEditor::handleWheel (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const float x = (float) (e.x - ruler.getX() - headerWidth);

    if (e.mods.isCommandDown())
    {
        const double factor = std::pow (1.6, (double) wheel.deltaY * 4.0);
        setZoom (view.pxPerSec * factor, view.timeFor (x), x);
        return true;
    }

    const float delta = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX
                      : (e.mods.isShiftDown() ? wheel.deltaY : 0.0f);

    if (delta == 0.0f)
        return false;

    view.start = juce::jmax (0.0, view.start - (double) delta * (getWaveWidth() / view.pxPerSec) * 0.4);
    noteManualScroll();
    updateScrollBar();
    repaintTimeline();
    return true;
}

void VocalCompAraEditor::setZoom (double pxPerSec, double anchorTime, float anchorX)
{
    view.pxPerSec = juce::jlimit (minZoom, maxZoom, pxPerSec);
    view.start = juce::jmax (0.0, anchorTime - (double) anchorX / view.pxPerSec);
    zoomSlider.setValue (view.pxPerSec, juce::dontSendNotification);
    noteManualScroll();
    updateScrollBar();
    repaintTimeline();
}

void VocalCompAraEditor::fitToTakes()
{
    if (controller == nullptr)
        return;

    const double start = controller->getSongStart();
    const double end = controller->getSongEnd();

    if (end <= start)
        return;

    const double length = end - start;
    view.pxPerSec = juce::jlimit (minZoom, maxZoom, getWaveWidth() / (length * 1.06));
    view.start = juce::jmax (0.0, start - length * 0.03);
    zoomSlider.setValue (view.pxPerSec, juce::dontSendNotification);
    updateScrollBar();
    repaintTimeline();
}

void VocalCompAraEditor::updateScrollBar()
{
    const double visible = getWaveWidth() / view.pxPerSec;
    const double songEnd = controller != nullptr ? controller->getSongEnd() : 0.0;

    hScroll.setRangeLimits (0.0, juce::jmax (songEnd + visible * 0.25, view.start + visible));
    hScroll.setCurrentRange (view.start, visible, juce::dontSendNotification);
}

void VocalCompAraEditor::scrollBarMoved (juce::ScrollBar*, double newRangeStart)
{
    view.start = juce::jmax (0.0, newRangeStart);
    noteManualScroll();
    repaintTimeline();
}

void VocalCompAraEditor::repaintTimeline()
{
    ruler.repaint();
    compStrip.repaint();
    playhead.repaint();

    for (auto* lane : lanes)
        lane->repaint();
}

//==============================================================================
void VocalCompAraEditor::forEachBeat (double t0, double t1, const std::function<void (double, bool, int)>& fn) const
{
    if (controller == nullptr)
        return;

    withTempoMap (controller->getMusicalContext(), [&] (const auto& tempo, const auto& bars)
    {
        const double b0 = bars.getBeatForQuarter (tempo.getQuarterForTime (t0));
        const double b1 = bars.getBeatForQuarter (tempo.getQuarterForTime (t1));

        if (b1 - b0 > 20000.0)
            return;

        const double pxPerBeat = (t1 - t0) * view.pxPerSec / juce::jmax (1.0, b1 - b0);
        const bool barsOnly = pxPerBeat < 7.0;

        for (auto beat = (int) std::ceil (b0); beat <= (int) std::floor (b1); ++beat)
        {
            const auto quarter = bars.getQuarterForBeat ((double) beat);
            const bool isBar = juce::roundToInt (bars.getBeatDistanceFromBarStartForQuarter (quarter)) == 0;

            if (barsOnly && ! isBar)
                continue;

            fn (tempo.getTimeForQuarter (quarter), isBar, bars.getBarIndexForQuarter (quarter) + 1);
        }
    });
}

bool VocalCompAraEditor::hasTempoGrid() const
{
    return controller != nullptr && withTempoMap (controller->getMusicalContext(), [] (const auto&, const auto&) {});
}

double VocalCompAraEditor::snapTime (double t, const juce::ModifierKeys& mods) const
{
    if (controller == nullptr || ! snapButton.getToggleState() || mods.isAltDown())
        return t;

    double snapped = t;

    withTempoMap (controller->getMusicalContext(), [&] (const auto& tempo, const auto& bars)
    {
        const double beat = std::round (bars.getBeatForQuarter (tempo.getQuarterForTime (t)));
        snapped = tempo.getTimeForQuarter (bars.getQuarterForBeat (beat));
    });

    return juce::jmax (0.0, snapped);
}

//==============================================================================
void VocalCompAraEditor::rebuildLanes()
{
    const auto takes = controller != nullptr ? controller->getTakes() : std::vector<juce::ARARegionSequence*>();

    if (takes != laneSequences)
    {
        laneSequences = takes;
        lanes.clear();

        for (int i = 0; i < (int) takes.size(); ++i)
            laneHolder.addAndMakeVisible (lanes.add (new AraTakeLane (*this, *takes[(size_t) i], i)));

        resized();
    }

    if (! hasFitted && controller != nullptr && controller->getSongEnd() > 0.0 && ruler.getWidth() > headerWidth)
    {
        hasFitted = true;
        fitToTakes();
    }

    refreshState();
}

void VocalCompAraEditor::refreshState()
{
    if (controller == nullptr)
        return;

    undoButton.setEnabled (controller->canUndo());
    redoButton.setEnabled (controller->canRedo());
    undoButton.setTooltip (controller->canUndo() ? "Undo: " + controller->getUndoDescription() + "  (Ctrl+Z)" : "Nothing to undo");
    redoButton.setTooltip (controller->canRedo() ? "Redo: " + controller->getRedoDescription() + "  (Ctrl+Y)" : "Nothing to redo");
    resetButton.setEnabled (! lanes.isEmpty());
    fitButton.setEnabled (! lanes.isEmpty());
    snapButton.setEnabled (hasTempoGrid());

    if (! juce::approximatelyEqual ((float) crossfadeSlider.getValue(), controller->getCrossfadeMs()))
        crossfadeSlider.setValue (controller->getCrossfadeMs(), juce::dontSendNotification);

    const auto bits = controller->getCompSegments().size();
    juce::String status = juce::String (lanes.size()) + (lanes.size() == 1 ? " take" : " takes")
                        + "  |  " + juce::String ((int) bits) + (bits == 1 ? " bit" : " bits");

    if (controller->getAudition() != nullptr)
        status << "  |  SOLO (Esc)";

    if (controller->sampleRateMismatch.load())
        status << "  |  Sample rate mismatch";

    statusLabel.setText (status, juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId, controller->sampleRateMismatch.load() ? juce::Colour (0xffff8a65)
                                                                                           : juce::Colours::white.withAlpha (0.6f));
    statusLabel.setTooltip (controller->sampleRateMismatch.load()
                                ? "A take was recorded at a different sample rate than the project, so it can't play. "
                                  "Set the project to the take's sample rate."
                                : juce::String());

    updateScrollBar();
    repaintTimeline();
    repaint();
}

void VocalCompAraEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    rebuildLanes();

    if (controller != nullptr && controller->getEditCount() != lastEditCount)
    {
        lastEditCount = controller->getEditCount();
        showToast (controller->getLastAction());
    }
}

void VocalCompAraEditor::didEndEditing (juce::ARADocument*)
{
    rebuildLanes();
}

void VocalCompAraEditor::timerCallback()
{
    if (controller == nullptr)
        return;

    const bool playing = isHostPlaying();
    playButton.setButtonText (playing ? "Stop" : "Play");

    // Some hosts never report their loop state; only follow it once it has been seen.
    const bool hostLooping = processorRef.playHeadState.isLooping.load();
    hostLoopSeen = loopRange.has_value() && (hostLoopSeen || hostLooping);

    if (hostLoopSeen && playing && ! hostLooping)
        loopRange.reset();  // looping was switched off in the DAW

    const bool looping = loopRange.has_value();

    if (loopButton.getToggleState() != looping)
    {
        loopButton.setToggleState (looping, juce::dontSendNotification);
        loopButton.setColour (juce::TextButton::buttonColourId, looping ? juce::Colour (0xffd4b45a) : juce::Colour (VocLookAndFeel::bgButton));
        ruler.repaint();
    }

    // Keep the playhead in view while the song plays, unless the user just scrolled or zoomed.
    if (playing && ! tour.isRunning() && juce::Time::getMillisecondCounter() - lastManualScroll > followPauseMs)
    {
        const double t = getPlayheadTime();
        const double visible = getWaveWidth() / view.pxPerSec;

        if (t > view.start + visible * 0.95 || t < view.start)
        {
            view.start = juce::jmax (0.0, t - visible * 0.05);
            updateScrollBar();
            repaintTimeline();
        }
    }

    if (toast.isNotEmpty() && juce::Time::getMillisecondCounter() >= toastUntil)
    {
        toast.clear();
        updateHint();
    }

    playhead.update();
    compStrip.updateCurrentBit();
}
