#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../CompSession.h"

//==============================================================================
/**
    "Vocal Comp Link" - lives on a track in the DAW.

    - Pick takes + a backing mix from the project's recording folder and
      launch Vocal Comp with them (via a .vcsession file).
    - Reports the host tempo / playhead so the comp grid and song position
      line up with the DAW.
    - Watches for the finished comp and plays it back in sync with the host
      transport, or lets it be dragged onto a track.
*/
class VocalCompLinkProcessor : public juce::AudioProcessor,
                               public juce::ChangeBroadcaster,
                               private juce::Timer
{
public:
    VocalCompLinkProcessor();
    ~VocalCompLinkProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    struct FolderEntry
    {
        juce::File file;
        double lengthSec = 0.0;
        juce::Time modified;
    };

    /** Audio files in the takes folder, newest first. */
    std::vector<FolderEntry> scanTakesFolder() const;

    juce::File takesFolder;
    bool includeSubfolders = false;
    juce::Array<juce::File> selectedTakes;
    juce::File backingFile;
    juce::String sessionName { "Lead Vocal" };
    double songOffsetSec = 0.0;

    std::atomic<bool> playComp { true };
    std::atomic<bool> replaceInput { false };
    std::atomic<float> compGain { 1.0f };

    //---- Host info (written on the audio thread) -------------------------------
    double getHostBpm() const noexcept { return hostBpm.load(); }
    int getHostTimeSigNumerator() const noexcept { return hostTsNum.load(); }
    int getHostTimeSigDenominator() const noexcept { return hostTsDen.load(); }
    double getHostPlayheadSeconds() const noexcept;
    bool isHostPlaying() const noexcept { return hostPlaying.load(); }

    //---- Vocal Comp hand-off ---------------------------------------------------
    juce::File getSessionFile() const;
    juce::File findVocalCompApp() const;
    void setVocalCompApp (const juce::File& exe);

    /** Write the session and launch Vocal Comp. Returns an error message, or empty on success. */
    juce::String openInVocalComp();

    //---- Returned comp ---------------------------------------------------------
    juce::File getCompFile() const;
    bool isCompLoaded() const noexcept { return compLoaded.load(); }
    int getCompVersion() const noexcept { return loadedCompVersion; }
    juce::String getCompWrittenAt() const { return loadedCompWrittenAt; }
    double getCompLengthSeconds() const noexcept;

private:
    void timerCallback() override;
    void checkSessionForUpdates();
    void loadCompAsync (const juce::File& file);

    juce::AudioFormatManager formatManager;
    juce::File appOverride;

    std::atomic<double> hostBpm { 0.0 };
    std::atomic<int> hostTsNum { 4 }, hostTsDen { 4 };
    std::atomic<int64_t> playheadSample { 0 };
    std::atomic<bool> hostPlaying { false };
    std::atomic<double> hostSampleRate { 44100.0 };

    juce::CriticalSection compLock;
    juce::AudioBuffer<float> compAudio;      // song-aligned, at host rate
    double compAudioRate = 0.0;
    std::atomic<bool> compLoaded { false };

    juce::Time lastSessionModTime;
    int loadedCompVersion = -1;
    juce::String loadedCompWrittenAt;
    juce::File loadedCompFile;

    // Declared last so it is destroyed (and joined) before anything its jobs touch
    juce::ThreadPool loader { 1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalCompLinkProcessor)
};
