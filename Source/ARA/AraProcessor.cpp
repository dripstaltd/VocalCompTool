#include "AraProcessor.h"
#include "AraEditor.h"

VocalCompAraProcessor::VocalCompAraProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void VocalCompAraProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    playHeadState.update (juce::nullopt);
    prepareToPlayForARA (sampleRate, samplesPerBlock, getMainBusNumOutputChannels(), getProcessingPrecision());
}

void VocalCompAraProcessor::releaseResources()
{
    playHeadState.update (juce::nullopt);
    releaseResourcesForARA();
}

bool VocalCompAraProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
        && layouts.getMainInputChannelSet() == out;
}

void VocalCompAraProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto* hostPlayHead = getPlayHead();
    playHeadState.update (hostPlayHead != nullptr ? hostPlayHead->getPosition() : juce::nullopt);

    // Not in ARA mode: leave the track's audio untouched.
    processBlockForARA (buffer, isRealtime(), hostPlayHead);
}

double VocalCompAraProcessor::getTailLengthSeconds() const
{
    double tail = 0.0;
    return getTailLengthSecondsForARA (tail) ? tail : 0.0;
}

juce::AudioProcessorEditor* VocalCompAraProcessor::createEditor()
{
    return new VocalCompAraEditor (*this);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VocalCompAraProcessor();
}

const ARA::ARAFactory* JUCE_CALLTYPE createARAFactory()
{
    return juce::ARADocumentControllerSpecialisation::createARAFactory<VocalCompDocumentController>();
}
