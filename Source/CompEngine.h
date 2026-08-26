#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>
#include <atomic>

//==============================================================================
/** One imported vocal take (lane). */
struct Take
{
    juce::String name;
    juce::File file;
    juce::Colour colour;
    juce::AudioBuffer<float> audio;   // mono working buffer at host sample rate
    double sourceSampleRate = 44100.0;
    bool muted = false;
    /** Timeline shift in samples. Positive delays the take (waveform moves right). */
    int64_t offsetSamples = 0;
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
/**
    Holds takes + comp regions and renders the assembled vocal with
    short equal-power crossfades at region boundaries.
*/
class CompEngine
{
public:
    static constexpr int defaultCrossfadeSamples = 128; // ~3ms @ 44.1k
    static constexpr int numLaneColours = 8;

    CompEngine();

    //---- Takes ----------------------------------------------------------------
    bool importTake (const juce::File& file, double targetSampleRate);
    void removeTake (int index);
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

    //---- Regions (swipe-comp) -------------------------------------------------
    /** Replace overlapping regions with a new selection from `takeIndex`. */
    void swipeSelect (int takeIndex, int64_t startSample, int64_t endSample);

    void clearRegions();
    void removeRegion (int index);
    int getNumRegions() const noexcept { return (int) regions.size(); }
    CompRegion getRegion (int index) const;
    const std::vector<CompRegion>& getRegions() const noexcept { return regions; }

    /** Which take (if any) is active at this timeline sample. -1 = silence. */
    int getActiveTakeAt (int64_t sample) const noexcept;

    //---- Playback / export ----------------------------------------------------
    void setCrossfadeSamples (int samples) noexcept;
    int getCrossfadeSamples() const noexcept { return crossfadeSamples.load(); }

    int64_t getLengthSamples() const noexcept;
    double getSampleRate() const noexcept { return sampleRate; }
    void setSampleRate (double sr) noexcept { sampleRate = sr; }

    /** Render `numSamples` of the assembled comp starting at `timelinePos`. */
    void render (juce::AudioBuffer<float>& out, int64_t timelinePos, int numSamples) const;

    /** Write the full assembled comp to a WAV file. */
    bool exportComp (const juce::File& destFile) const;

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
    void notifyChanged();
    void sortAndMergeRegions();
    void applyCrossfade (juce::AudioBuffer<float>& buffer,
                         int fadeInStart, int fadeInLen,
                         int fadeOutStart, int fadeOutLen) const;

    /** Read take audio at a timeline sample, applying the take's offset. */
    float readTakeSample (const Take& take, int64_t timelineSample, int channel) const noexcept;

    /** Best lag L where other[i+L] ~= reference[i]; used to set other.offset. */
    static int64_t findAlignmentLag (const Take& reference, const Take& other, double sampleRate);

    juce::AudioFormatManager formatManager;
    juce::AudioThumbnailCache thumbnailCache { 32 };

    std::vector<Take> takes;
    std::vector<CompRegion> regions;
    double sampleRate = 44100.0;
    std::atomic<int> crossfadeSamples { defaultCrossfadeSamples };

    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompEngine)
};
