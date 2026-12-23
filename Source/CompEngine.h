#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "MixcraftProject.h"
#include <vector>
#include <atomic>

//==============================================================================
/** One imported vocal take (lane). */
struct Take
{
    juce::ValueTree arrangement;
    juce::String name;
    juce::File file;
    juce::Colour colour;
    juce::AudioBuffer<float> audio;   // mono working buffer at host sample rate
    double sourceSampleRate = 44100.0;
    bool muted = false;
    /** Timeline shift in samples. Positive delays the take (waveform moves right). */
    int64_t offsetSamples = 0;
    /** BWF time reference converted to the working rate, or -1 when the file has none. */
    int64_t timeReference = -1;
};

//==============================================================================
/** A contiguous selection from one take on the timeline. */
struct CompRegion
{
    int takeIndex = 0;
    int64_t startSample = 0;
    int64_t endSample = 0;

    int64_t length() const noexcept { return juce::jmax<int64_t> (0, endSample - startSample); }
};

//==============================================================================
/** Reference mix (exported from the DAW) played under the takes; never exported. */
struct BackingTrack
{
    juce::ValueTree arrangement;
    juce::File file;
    juce::AudioBuffer<float> audio;   // stereo at working sample rate
    float gain = 0.8f;
    bool muted = false;

    bool isLoaded() const noexcept { return audio.getNumSamples() > 0; }
};

//==============================================================================
/**
    Holds takes + comp regions and renders the assembled vocal with
    short equal-power crossfades at region boundaries.

    Timeline sample 0 is the start of the takes. `songOffsetSamples` says where
    that point sits in the DAW song, which lines the backing track (assumed to
    be a mixdown starting at song time 0) up with the vocals.
*/
class CompEngine
{
public:
    static constexpr int defaultCrossfadeSamples = 128; // ~3ms @ 44.1k
    static constexpr int numLaneColours = 8;

    CompEngine();

    //---- Takes ----------------------------------------------------------------
    juce::Result importMixcraftTracks (const std::vector<MixcraftProject::Clip>& clips,
                                      int vocalTrack, int backingTrack, double rate);
    bool importTake (const juce::File& file, double targetSampleRate);
    void removeTake (int index);
    /** Put takes in a new order (order[i] = old index of the new take i). Only before comping. */
    void reorderTakes (const std::vector<int>& order);
    void clearTakes();
    int getNumTakes() const noexcept { return (int) takes.size(); }
    Take* getTake (int index) noexcept;
    const Take* getTake (int index) const noexcept;
    void setTakeColour (int index, juce::Colour c);
    void setTakeMuted (int index, bool muted);
    void renameTake (int index, const juce::String& name);

    void setTakeOffsetSamples (int index, int64_t offsetSamples);
    void nudgeTakeOffsetMs (int index, double deltaMs);
    void resetTakeOffset (int index);
    void resetAllOffsets();

    /**
        Cross-correlate every take against `referenceIndex` and set offsets
        so waveforms line up. Returns how many takes were adjusted.
        Does nothing to the reference take's offset (keeps it as the anchor).
    */
    int autoAlignTakes (int referenceIndex = 0);

    /**
        If takes carry BWF time references (recording position in the DAW),
        place them relative to the earliest one and set the song offset.
        Only applies while the comp is untouched. Returns true if applied.
    */
    bool applyTimestampAlignment();

    /** Place every take and the song offset at once, e.g. from the DAW project. Not undoable. */
    void placeTakes (const std::vector<int64_t>& takeOffsets, int64_t songOffset);

    //---- Backing track --------------------------------------------------------
    bool loadBacking (const juce::File& file, double targetSampleRate);
    void clearBacking();
    const BackingTrack& getBacking() const noexcept { return backing; }
    bool hasBacking() const noexcept { return backing.isLoaded(); }
    void setBackingGain (float gain) noexcept;
    void setBackingMuted (bool muted) noexcept;

    void setSongOffsetSamples (int64_t samples);
    void nudgeSongOffsetMs (double deltaMs);
    int64_t getSongOffsetSamples() const noexcept { return songOffsetSamples.load(); }

    //---- Tempo grid -----------------------------------------------------------
    void setTempo (double bpm, int timeSigNumerator);
    double getBpm() const noexcept { return bpm; }
    int getTimeSigNumerator() const noexcept { return timeSigNumerator; }
    bool hasTempo() const noexcept { return bpm > 0.0; }
    double getBeatLengthSamples() const noexcept;
    /** Timeline sample of the beat nearest to `sample` (beats counted from song start). */
    int64_t snapToBeat (int64_t sample) const noexcept;

    //---- Regions (swipe-comp) -------------------------------------------------
    /** Replace overlapping regions with a new selection from `takeIndex`. */
    void swipeSelect (int takeIndex, int64_t startSample, int64_t endSample);

    void clearRegions();
    void removeRegion (int index);
    bool hasCompAudio() const noexcept { return hasRegions.load(); }
    int getNumRegions() const noexcept { return (int) regions.size(); }
    CompRegion getRegion (int index) const;
    const std::vector<CompRegion>& getRegions() const noexcept { return regions; }
    int getRegionIndexAt (int64_t sample) const noexcept;

    /** Switch the region under `sample` to another take (keyboard comping). */
    bool assignTakeAt (int64_t sample, int takeIndex);
    /** Move the region under `sample` to the previous/next take. */
    bool stepTakeAt (int64_t sample, int direction);

    /** Make a region the part that Up / Down moves. Swipes, take changes and edge drags also select. */
    void selectRegion (int index);
    /** The last swiped or selected part with its current take, or an empty region once it is gone. */
    CompRegion getSelectedPart() const noexcept;
    /** Move only the selected part to the previous/next take; neighbours keep theirs. */
    bool stepSelectedPart (int direction);

    /** Call once when a boundary drag starts (records one undo step). */
    void beginEdgeDrag();
    /** Move a region edge; an abutting neighbour follows so no gap opens up. */
    void moveRegionEdge (int regionIndex, bool startEdge, int64_t newSample);

    /** Which take (if any) is active at this timeline sample. -1 = silence. */
    int getActiveTakeAt (int64_t sample) const noexcept;

    //---- Undo -----------------------------------------------------------------
    bool canUndo() const noexcept { return ! undoStack.empty(); }
    bool canRedo() const noexcept { return ! redoStack.empty(); }
    void undo();
    void redo();

    //---- Playback / export ----------------------------------------------------
    void setCrossfadeSamples (int samples) noexcept;
    int getCrossfadeSamples() const noexcept { return crossfadeSamples.load(); }

    int64_t getLengthSamples() const noexcept;
    /** Comp length, extended to the end of the backing track if that is longer. Audio-thread safe. */
    int64_t getPlaybackLengthSamples() const noexcept { return cachedPlaybackLength.load(); }
    double getSampleRate() const noexcept { return sampleRate; }
    void setSampleRate (double sr) noexcept { sampleRate = sr; }

    /** Overwrite out[outStart, outStart+numSamples) with the comp from `timelinePos`. */
    void render (juce::AudioBuffer<float>& out, int64_t timelinePos, int numSamples, int outStart = 0) const;
    /** Overwrite the range with one raw take (audition / solo). */
    void renderTake (juce::AudioBuffer<float>& out, int takeIndex, int64_t timelinePos, int numSamples, int outStart = 0) const;
    /** Mix the backing track into the range. */
    void addBacking (juce::AudioBuffer<float>& out, int64_t timelinePos, int numSamples, int outStart = 0) const;

    /**
        Write the assembled comp to a WAV file, starting at `timelineStart`.
        Negative starts prepend silence (used to pad the file to song start).
    */
    bool exportComp (const juce::File& destFile, int64_t timelineStart = 0) const;

    //---- State ----------------------------------------------------------------
    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& tree, double targetSampleRate);

    juce::AudioThumbnailCache& getThumbnailCache() noexcept { return thumbnailCache; }
    juce::AudioFormatManager& getFormatManager() noexcept { return formatManager; }

    static juce::Colour laneColour (int index) noexcept;

    /** Listeners notified on the message thread when takes/regions change. */
    class Listener
    {
    public:
        virtual ~Listener() = default;
        virtual void compChanged() = 0;
    };

    void addListener (Listener* l) { listeners.add (l); }
    void removeListener (Listener* l) { listeners.remove (l); }

private:
    struct Snapshot
    {
        std::vector<CompRegion> regions;
        std::vector<int64_t> offsets;
        std::vector<bool> muted;
    };

    Snapshot makeSnapshot() const;
    void restoreSnapshot (const Snapshot& s);
    void pushUndo();
    void clearHistory();

    void notifyChanged();
    void sortAndMergeRegions();

    bool assembleLane (const juce::ValueTree&, double rate, bool mono, juce::AudioBuffer<float>&);

    /** Decode a file and resample to `targetSampleRate`. Returns false on failure. */
    bool readAudioFile (const juce::File& file, double targetSampleRate, bool mixToMono,
                        juce::AudioBuffer<float>& dest, double& sourceRate, int64_t& timeRef);

    /** Read take audio at a timeline sample, applying the take's offset. */
    float readTakeSample (const Take& take, int64_t timelineSample) const noexcept;

    /** Best lag L where other[i+L] ~= reference[i]; used to set other.offset. */
    static int64_t findAlignmentLag (const Take& reference, const Take& other, double sampleRate);

    juce::AudioFormatManager formatManager;
    juce::AudioThumbnailCache thumbnailCache { 32 };

    /** Held by the message thread while mutating audio data; the audio thread only try-locks. */
    juce::CriticalSection renderLock;

    std::vector<Take> takes;
    std::vector<CompRegion> regions;
    CompRegion selectedPart;
    BackingTrack backing;
    double sampleRate = 44100.0;
    std::atomic<int> crossfadeSamples { defaultCrossfadeSamples };
    std::atomic<int64_t> songOffsetSamples { 0 };
    std::atomic<bool> hasRegions { false };
    std::atomic<int64_t> cachedPlaybackLength { 0 };
    double bpm = 0.0;
    int timeSigNumerator = 4;

    std::vector<Snapshot> undoStack, redoStack;
    static constexpr size_t maxUndoSteps = 100;

    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompEngine)
};
