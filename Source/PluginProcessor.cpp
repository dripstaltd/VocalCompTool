#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
VocalCompAudioProcessor::VocalCompAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

VocalCompAudioProcessor::~VocalCompAudioProcessor() = default;

//==============================================================================
void VocalCompAudioProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate = sampleRate;
    compEngine.setSampleRate (sampleRate);
}

void VocalCompAudioProcessor::releaseResources() {}

bool VocalCompAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::disabled()
     && layouts.getMainInputChannelSet() != layouts.getMainOutputChannelSet())
        return false;

    return true;
}

void VocalCompAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ignoreUnused (midi);
    juce::ScopedNoDenormals noDenormals;

    buffer.clear();

    int64_t position = 0;
    bool playing = false;

    if (auto* head = getPlayHead())
    {
        if (auto pos = head->getPosition())
        {
            if (auto samplePos = pos->getTimeInSamples())
                position = *samplePos;

            playing = pos->getIsPlaying();
        }
    }

    hostPlaying.store (playing);
    playheadSample.store (position);

    if (playing)
    {
        previewPlaying.store (false);
        compEngine.render (buffer, position, buffer.getNumSamples());
    }
    else if (previewPlaying.load())
    {
        auto previewPos = previewSample.load();
        compEngine.render (buffer, previewPos, buffer.getNumSamples());
        previewPos += buffer.getNumSamples();
        previewSample.store (previewPos);

        if (previewPos >= compEngine.getLengthSamples())
        {
            previewPlaying.store (false);
            previewSample.store (previewStartSample.load());
        }
    }
}

//==============================================================================
void VocalCompAudioProcessor::setPreviewStartPosition (int64_t sample) noexcept
{
    sample = juce::jmax<int64_t> (0, sample);
    previewStartSample.store (sample);

    if (! previewPlaying.load())
        previewSample.store (sample);
}

void VocalCompAudioProcessor::setPreviewPlaying (bool shouldPlay)
{
    if (shouldPlay)
    {
        previewSample.store (previewStartSample.load());
        previewPlaying.store (true);
    }
    else
    {
        previewPlaying.store (false);
        previewSample.store (previewStartSample.load());
    }
}

void VocalCompAudioProcessor::togglePreviewPlaying()
{
    setPreviewPlaying (! previewPlaying.load());
}

//==============================================================================
void VocalCompAudioProcessor::importExternalEditorFiles (const juce::Array<juce::File>& files)
{
    const double sr = currentSampleRate > 0.0 ? currentSampleRate : 44100.0;

    for (const auto& file : files)
    {
        if (! file.existsAsFile())
            continue;

        // Skip duplicates (same path already imported)
        bool already = false;

        for (int i = 0; i < compEngine.getNumTakes(); ++i)
        {
            if (auto* t = compEngine.getTake (i))
            {
                if (t->file == file)
                {
                    already = true;
                    break;
                }
            }
        }

        if (already)
            continue;

        if (compEngine.importTake (file, sr))
        {
            // First Mixcraft-opened file is where we write the finished comp back
            if (mixcraftReturnFile == juce::File{})
                mixcraftReturnFile = file;
        }
    }
}

bool VocalCompAudioProcessor::saveCompToMixcraft()
{
    if (mixcraftReturnFile == juce::File{})
        return false;

    if (compEngine.getNumRegions() <= 0)
        return false;

    return compEngine.exportComp (mixcraftReturnFile);
}

//==============================================================================
void VocalCompAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = compEngine.toValueTree().createXml())
        copyXmlToBinary (*xml, destData);
}

void VocalCompAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        compEngine.fromValueTree (tree, currentSampleRate > 0.0 ? currentSampleRate : 44100.0);
    }
}

//==============================================================================
juce::AudioProcessorEditor* VocalCompAudioProcessor::createEditor()
{
    return new VocalCompAudioProcessorEditor (*this);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VocalCompAudioProcessor();
}
