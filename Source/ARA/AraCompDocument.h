#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "CompRanges.h"

#include <map>

/** "1:05.3" style song time for labels and messages. */
inline juce::String formatSongTime (double seconds)
{
    seconds = juce::jmax (0.0, seconds);
    const auto minutes = (int) (seconds / 60.0);
    return juce::String (minutes) + ":" + juce::String (seconds - minutes * 60.0, 1).paddedLeft ('0', 4);
}

inline juce::String formatSongSpan (vcara::Span span)
{
    return formatSongTime (span.start) + " to " + formatSongTime (span.end);
}

//==============================================================================
/** Per-clip comp data: which parts of the clip's audio are used in the comp.

    Stored in modification time (seconds into the clip's audio), so the choice moves
    with the clip if it is moved in the DAW. Written on the message thread under the
    controller's write lock; read by the audio thread under its read lock.
*/
class CompModification : public juce::ARAAudioModification
{
public:
    CompModification (juce::ARAAudioSource* source,
                      ARA::ARAAudioModificationHostRef hostRef,
                      const juce::ARAAudioModification* optionalModificationToClone);

    vcara::SpanList active;

    /** False until the comp has decided what this clip plays (new clips fill gaps). */
    bool initialised = false;
};

//==============================================================================
/**
    Shared comp for every Vocal Comp ARA instance in a DAW project.

    Each region sequence (DAW track) with the plug-in on it is a take. Every take track
    plays only the parts of its clips that are in the comp, so the DAW's tracks add up
    to the finished vocal. The comp is saved inside the DAW project via ARA archiving.
*/
class VocalCompDocumentController : public juce::ARADocumentControllerSpecialisation,
                                    public juce::ChangeBroadcaster,
                                    private juce::AsyncUpdater
{
public:
    using ARADocumentControllerSpecialisation::ARADocumentControllerSpecialisation;
    ~VocalCompDocumentController() override;

    static VocalCompDocumentController* get (ARA::PlugIn::DocumentController* dc)
    {
        return getSpecialisedDocumentController<VocalCompDocumentController> (dc);
    }

    //==============================================================================
    // Queries (message thread)
    std::vector<juce::ARARegionSequence*> getTakes();
    juce::String getTakeName (juce::ARARegionSequence& take, int index) const;
    juce::Colour getTakeColour (juce::ARARegionSequence& take, int index) const;
    static juce::Colour paletteColour (int index);

    /** Active parts of a clip in song time, clipped to the clip. */
    vcara::SpanList getActiveSongSpans (juce::ARAPlaybackRegion& region) const;
    std::vector<vcara::Segment> getCompSegments();
    double getSongStart();
    double getSongEnd();
    juce::ARAMusicalContext* getMusicalContext();

    /** Index of the take playing at songTime, or -1 for silence. */
    int getTakeIndexAt (double songTime);
    bool takeHasAudioAt (juce::ARARegionSequence& take, double songTime) const;
    /** The take's clip under songTime, if any. */
    juce::ARAPlaybackRegion* getClipAt (juce::ARARegionSequence& take, double songTime) const;

    //==============================================================================
    // Editing (message thread). Each returns false when nothing changed (no undo step is added).
    bool assignRange (juce::ARARegionSequence& take, vcara::Span songSpan);
    bool assignBitAt (juce::ARARegionSequence& take, double songTime);
    bool assignTakeAt (int takeIndex, double songTime);
    /** Next / previous take that has singing at songTime takes over that bit. */
    bool cycleTakeAt (double songTime, int direction);
    bool silenceRange (vcara::Span songSpan);
    bool silenceBitAt (double songTime);
    /** Moves the join between two bits; the bit on the growing side takes over. */
    bool moveEdge (double edge, double to);
    bool resetComp();

    bool canUndo() const noexcept { return ! undoStack.empty(); }
    bool canRedo() const noexcept { return ! redoStack.empty(); }
    juce::String getUndoDescription() const { return undoStack.empty() ? juce::String() : undoStack.back().what; }
    juce::String getRedoDescription() const { return redoStack.empty() ? juce::String() : redoStack.back().what; }
    bool undo();
    bool redo();

    /** Plain-words description of the last change, and a counter that goes up with every change. */
    juce::String getLastAction() const { return lastAction; }
    int getEditCount() const noexcept { return editCount; }

    void setCrossfadeMs (float ms);
    float getCrossfadeMs() const noexcept { return crossfadeMs.load(); }

    void setAudition (juce::ARARegionSequence* take);
    juce::ARARegionSequence* getAudition() const noexcept { return audition.load(); }

    /** Host transport, when the DAW offers it. */
    bool hasHostTransport();
    void requestPlay (bool shouldPlay);
    void requestPosition (double songTime);
    void requestLoop (vcara::Span songSpan);
    void requestLoopOff();

    //==============================================================================
    // Audio thread
    juce::ScopedTryReadLock getProcessingLock() { return juce::ScopedTryReadLock { processLock }; }

    std::atomic<juce::ARARegionSequence*> audition { nullptr };
    std::atomic<float> crossfadeMs { 10.0f };
    std::atomic<bool> sampleRateMismatch { false };

protected:
    void willBeginEditing (juce::ARADocument*) override;
    void didEndEditing (juce::ARADocument*) override;
    void willDestroyRegionSequence (juce::ARARegionSequence*) override;
    void didEnableAudioSourceSamplesAccess (juce::ARAAudioSource*, bool) override;

    juce::ARAAudioModification* doCreateAudioModification (juce::ARAAudioSource* audioSource,
                                                           ARA::ARAAudioModificationHostRef hostRef,
                                                           const juce::ARAAudioModification* optionalModificationToClone) noexcept override;
    juce::ARAPlaybackRenderer* doCreatePlaybackRenderer() noexcept override;

    bool doRestoreObjectsFromStream (juce::ARAInputStream& input, const juce::ARARestoreObjectsFilter* filter) noexcept override;
    bool doStoreObjectsToStream (juce::ARAOutputStream& output, const juce::ARAStoreObjectsFilter* filter) noexcept override;

private:
    struct ClipState
    {
        bool initialised = false;
        vcara::SpanList active;

        bool operator== (const ClipState& o) const { return initialised == o.initialised && active == o.active; }
    };

    using Snapshot = std::map<std::string, ClipState>;

    struct UndoEntry
    {
        Snapshot clips;
        juce::String what;
    };

    void handleAsyncUpdate() override;
    std::vector<CompModification*> getAllModifications();
    Snapshot takeSnapshot();
    void restoreSnapshot (const Snapshot& snapshot);
    /** Runs edit under the write lock; adds an undo step and notifies the host only if the comp changed. */
    bool applyEdit (const juce::String& what, const std::function<void()>& edit);
    void applyToClips (const vcara::SpanList& targets, juce::ARARegionSequence* winner);
    bool initialiseNewClips();
    void notifyCompChanged();
    void setLastAction (const juce::String& what);

    juce::ReadWriteLock processLock;
    std::vector<UndoEntry> undoStack, redoStack;
    juce::String lastAction;
    int editCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalCompDocumentController)
};
