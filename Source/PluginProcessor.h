#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "CompEngine.h"
#include "CompSession.h"
#include "MixcraftProject.h"

//==============================================================================
class VocalCompAudioProcessor : public juce::AudioProcessor
{
public:
    VocalCompAudioProcessor();
    ~VocalCompAudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==============================================================================
    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //==============================================================================
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    CompEngine& getCompEngine() noexcept { return compEngine; }
    const CompEngine& getCompEngine() const noexcept { return compEngine; }

    /** Current host playhead position in samples (updated each processBlock). */
    int64_t getPlayheadSample() const noexcept { return playheadSample.load(); }
    bool isHostPlaying() const noexcept { return hostPlaying.load(); }

    /** Manual preview when host is stopped (editor play button / spacebar). */
    void setPreviewPlaying (bool shouldPlay);
    void togglePreviewPlaying();
    bool isPreviewPlaying() const noexcept { return previewPlaying.load(); }

    /** Cue point: preview starts here; stop returns here. Ruler click sets this. */
    void setPreviewStartPosition (int64_t sample) noexcept;
    int64_t getPreviewStartPosition() const noexcept { return previewStartSample.load(); }

    // A host can suspend processBlock while stopped. The editor may then
    // supply an output clock until the host starts transporting again.
    unsigned getHostBlockCount() const noexcept { return hostBlocks.load(); }
    void usePreviewOutput (bool active) { previewOutput.store (active); }
    void renderPreviewBlock (juce::AudioBuffer<float>&, int start, int count);
    int64_t getPreviewPosition() const noexcept { return previewSample.load(); }

    /** Where keyboard comping acts: the moving preview position, or the cue when stopped. */
    int64_t getEditPosition() const noexcept;

    //---- Loop -----------------------------------------------------------------
    void setLoopRange (int64_t start, int64_t end) noexcept;
    int64_t getLoopStart() const noexcept { return loopStart.load(); }
    int64_t getLoopEnd() const noexcept { return loopEnd.load(); }
    bool hasLoopRange() const noexcept { return loopEnd.load() > loopStart.load(); }
    void setLoopEnabled (bool shouldLoop) noexcept { loopEnabled.store (shouldLoop); }
    bool isLoopEnabled() const noexcept { return loopEnabled.load(); }

    //---- Audition -------------------------------------------------------------
    /** Preview one raw take instead of the comp. -1 = play the comp. */
    void setAuditionTake (int takeIndex) noexcept { auditionTake.store (takeIndex); }
    int getAuditionTake() const noexcept { return auditionTake.load(); }

    double getCurrentSampleRate() const noexcept { return currentSampleRate; }

    //==============================================================================
    /**
        Files sent by Mixcraft via "Edit in external editor". The clip on the top lane
        (or, without a saved project, the first file) is the backing; the rest are takes,
        placed and ordered as in the saved project.
    */
    void importExternalEditorFiles (const juce::Array<juce::File>& files);
    juce::File getMixcraftReturnFile() const { return mixcraftReturnFile; }
    bool hasMixcraftReturnFile() const { return mixcraftReturnFile.existsAsFile(); }

    /** Write the assembled comp over the Mixcraft-opened file, then Mixcraft reloads it. */
    bool saveCompToMixcraft();

    //---- Link sessions --------------------------------------------------------
    /** Load a session written by the Vocal Comp Link plug-in (replaces current takes). */
    bool openSession (const juce::File& sessionFile);
    bool hasSession() const noexcept { return session.has_value(); }
    juce::File getSessionFile() const { return sessionFile; }
    juce::File getSessionReturnFile() const { return session ? session->returnFile : juce::File{}; }

    /** Write the song-aligned comp for Link to pick up, and store the edit in the session. */
    bool saveCompToSession();
    /** Store the current edit state in the session file without rendering. */
    void persistSession();

    juce::Result openMixcraftTracks (const std::vector<MixcraftProject::Clip>&, int vocal, int music);
    enum class SaveTarget { insert, none, linkSession, mixcraftExternalEditor };
    SaveTarget getSaveTarget() const;

private:
    void renderPreview (juce::AudioBuffer<float>& buffer, int64_t timelinePos, int numSamples, int outStart);

    bool isExternalEditorFile (const juce::File& file) const;
    void startNewExternalEditorComp();
    bool findMixcraftProject (const juce::File& newFile = {});
    const MixcraftProject::Clip* findMixcraftClip (const juce::File& file) const;
    bool shouldBeBacking (const juce::File& file) const;
    void sortTakesByLane();
    bool alignToMixcraftProject (int firstNewTake);
    void chooseReturnFile();

    CompEngine compEngine;
    double currentSampleRate = 44100.0;
    juce::File mixcraftReturnFile;

    bool externalEditorStarted = false;
    std::vector<MixcraftProject::Clip> mixcraftClips;
    /** Song time (ms) of timeline sample 0 once takes have been placed from the project. */
    std::optional<double> mixcraftOriginMs;

    std::optional<CompSession> session;
    juce::File sessionFile;

    std::atomic<double> hostTempo { 0.0 };
    std::atomic<int> hostBeats { 4 };
    std::atomic<int64_t> playheadSample { 0 };
    std::atomic<bool> hostPlaying { false };
    std::atomic<unsigned> hostBlocks { 0 };
    std::atomic<bool> previewOutput { false };
    std::atomic<bool> previewPlaying { false };
    std::atomic<int64_t> previewSample { 0 };
    std::atomic<int64_t> previewStartSample { 0 };

    std::atomic<bool> loopEnabled { false };
    std::atomic<int64_t> loopStart { 0 };
    std::atomic<int64_t> loopEnd { 0 };
    std::atomic<int> auditionTake { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalCompAudioProcessor)
};
