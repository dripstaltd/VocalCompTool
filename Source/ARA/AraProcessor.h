#pragma once

#include "AraCompDocument.h"

//==============================================================================
/** Host transport as seen by this instance, for the editor's playhead. */
struct PlayHeadState
{
    void update (const juce::Optional<juce::AudioPlayHead::PositionInfo>& info)
    {
        isPlaying.store (info.hasValue() && info->getIsPlaying(), std::memory_order_relaxed);
        isLooping.store (info.hasValue() && info->getIsLooping(), std::memory_order_relaxed);

        if (info.hasValue())
            if (auto t = info->getTimeInSeconds())
                timeInSeconds.store (*t, std::memory_order_relaxed);
    }

    std::atomic<bool> isPlaying { false }, isLooping { false };
    std::atomic<double> timeInSeconds { 0.0 };
};

//==============================================================================
/**
    Vocal Comp ARA: put it on every take track. In an ARA host the DAW hands it the
    clips directly, so there is nothing to export and nothing to import back.
    Without ARA it simply passes audio through.
*/
class VocalCompAraProcessor : public juce::AudioProcessor,
                              public juce::AudioProcessorARAExtension
{
public:
    VocalCompAraProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    /** The comp lives in the DAW project's ARA archive, not in plug-in state. */
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}

    PlayHeadState playHeadState;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalCompAraProcessor)
};
