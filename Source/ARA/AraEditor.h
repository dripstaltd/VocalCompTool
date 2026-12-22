#pragma once

#include "AraProcessor.h"
#include "AraViews.h"
#include "../VocLookAndFeel.h"
#include "../Help/GuidedTour.h"
#include "../Help/LearnPanel.h"

#include <optional>

//==============================================================================
class VocalCompAraEditor : public juce::AudioProcessorEditor,
                           public juce::AudioProcessorEditorARAExtension,
                           private juce::ChangeListener,
                           private juce::ARADocument::Listener,
                           private juce::ScrollBar::Listener,
                           private juce::Timer
{
public:
    explicit VocalCompAraEditor (VocalCompAraProcessor&);
    ~VocalCompAraEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress& key) override;
    void mouseDown (const juce::MouseEvent& e) override;

    //==============================================================================
    // Shared with the timeline views
    static constexpr int headerWidth = 170;

    VocalCompDocumentController* getController() const noexcept { return controller; }
    const TimeView& getView() const noexcept { return view; }
    WaveformCache& getWaveforms() noexcept { return waveforms; }

    /** Host playhead, or the spot the user just clicked while the DAW catches up. */
    double getPlayheadTime() const noexcept;
    bool isHostPlaying() const noexcept { return processorRef.playHeadState.isPlaying.load(); }

    /** Moves the DAW's playhead (shown straight away). */
    void setPosition (double songTime);
    /** Plays from a little before songTime, so you hear what leads into it. */
    void playFrom (double songTime);
    void toggleLoopAt (double songTime);
    std::optional<vcara::Span> getLoopRange() const noexcept { return loopRange; }

    /** Calls fn (time, isBarStart, barNumber) for the DAW's beats in [t0, t1]; nothing without tempo info. */
    void forEachBeat (double t0, double t1, const std::function<void (double, bool, int)>& fn) const;
    bool hasTempoGrid() const;
    /** Snaps to the nearest beat when Snap is on (holding Alt bypasses it). */
    double snapTime (double t, const juce::ModifierKeys& mods = {}) const;

    bool handleWheel (const juce::MouseEvent& eventInEditor, const juce::MouseWheelDetails& wheel);
    void repaintTimeline();

    /** Hint bar: what the mouse would do right now (empty = default hint). */
    void setHoverHint (const juce::String& text);
    /** Hint bar: a short message about something that just happened. */
    void showToast (const juce::String& text);

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void didEndEditing (juce::ARADocument*) override;
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    void timerCallback() override;

    void setUpHelp();
    void rebuildLanes();
    void refreshState();
    void updateScrollBar();
    void updateHint();
    void setZoom (double pxPerSec, double anchorTime, float anchorX);
    void fitToTakes();
    void noteManualScroll() noexcept { lastManualScroll = juce::Time::getMillisecondCounter(); }
    int getWaveWidth() const;

    VocalCompAraProcessor& processorRef;
    VocLookAndFeel lookAndFeel;
    VocalCompDocumentController* controller = nullptr;
    juce::ARADocument* document = nullptr;

    TimeView view;
    WaveformCache waveforms { *this };

    juce::Label titleLabel, hintLabel, statusLabel, crossfadeLabel, zoomLabel;
    juce::TextButton playButton { "Play" }, loopButton { "Loop" }, undoButton { "Undo" }, redoButton { "Redo" },
                     resetButton { "Start Again" }, fitButton { "Fit" }, snapButton { "Snap" };
    juce::Slider crossfadeSlider, zoomSlider;

    AraRuler ruler { *this };
    AraCompStrip compStrip { *this };
    juce::Viewport laneViewport;
    juce::Component laneHolder;
    juce::OwnedArray<AraTakeLane> lanes;
    std::vector<juce::ARARegionSequence*> laneSequences;
    juce::ScrollBar hScroll { false };
    AraPlayheadOverlay playhead { *this };

    juce::TextButton guideButton { "Guide" }, learnButton { "Learn" };
    LearnPanel learnPanel;
    GuidedTour tour;

    juce::TooltipWindow tooltips { this, 600 };

    std::optional<vcara::Span> loopRange;
    double clickedTime = -1.0, hostTimeAtClick = 0.0;
    juce::String hoverHint, toast;
    juce::uint32 toastUntil = 0, lastManualScroll = 0;
    int lastEditCount = 0;
    bool hasFitted = false, hostLoopSeen = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalCompAraEditor)
};
