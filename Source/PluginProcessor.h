#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "CompEngine.h"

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

    void setPreviewPosition (int64_t sample) noexcept { previewSample.store (sample); }
    int64_t getPreviewPosition() const noexcept { return previewSample.load(); }

    double getCurrentSampleRate() const noexcept { return currentSampleRate; }

    //==============================================================================
    /** Files sent by Mixcraft via "Edit in external editor". */
    void importExternalEditorFiles (const juce::Array<juce::File>& files);
    juce::File getMixcraftReturnFile() const { return mixcraftReturnFile; }
    bool hasMixcraftReturnFile() const { return mixcraftReturnFile.existsAsFile(); }

    /** Write the assembled comp over the Mixcraft-opened file, then Mixcraft reloads it. */
    bool saveCompToMixcraft();

private:
    CompEngine compEngine;
    double currentSampleRate = 44100.0;
    juce::File mixcraftReturnFile;

    std::atomic<int64_t> playheadSample { 0 };
    std::atomic<bool> hostPlaying { false };
    std::atomic<bool> previewPlaying { false };
    std::atomic<int64_t> previewSample { 0 };
    std::atomic<int64_t> previewStartSample { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalCompAudioProcessor)
};
