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
    if (sampleRate != compEngine.getSampleRate() && compEngine.getBacking().arrangement.isValid())
    {
        const double ratio = sampleRate / compEngine.getSampleRate();
        compEngine.fromValueTree (compEngine.toValueTree(), sampleRate);
        setLoopRange (std::llround (ratio * (double) getLoopStart()), std::llround (ratio * (double) getLoopEnd()));
        setPreviewStartPosition (std::llround (ratio * (double) getPreviewStartPosition()));
    }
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


    int64_t position = 0;
    bool playing = false;

    if (auto* head = getPlayHead())
    {
        if (auto pos = head->getPosition())
        {
            if (auto samplePos = pos->getTimeInSamples())
                position = *samplePos;

            if (auto tempo = pos->getBpm()) hostTempo.store (*tempo);
            if (auto ts = pos->getTimeSignature()) hostBeats.store (ts->numerator);
            playing = pos->getIsPlaying();
        }
    }

    ++hostBlocks;
    hostPlaying.store (playing);
    if (playing)
        previewPlaying.store (false);
    playheadSample.store (position);

    // On an existing vocal track leave the input alone until the first swipe.
    if (wrapperType != wrapperType_Standalone && ! compEngine.hasCompAudio()
        && (playing || ! previewPlaying.load()))
        return;
    buffer.clear();
    const int numSamples = buffer.getNumSamples();

    if (playing)
    {
        // The host is already playing the backing; only add the comp
        compEngine.render (buffer, position, numSamples);
        return;
    }

    if (! previewOutput.load())
        renderPreviewBlock (buffer, 0, numSamples);
}

void VocalCompAudioProcessor::renderPreviewBlock (juce::AudioBuffer<float>& buffer, int start, int numSamples)
{
    if (! previewPlaying.load()) return;
    auto initial = previewSample.load();
    auto pos = initial;
    const auto ls = loopStart.load();
    const auto end = compEngine.getPlaybackLengthSamples();
    const auto le = juce::jmin (end, loopEnd.load());
    const bool looping = loopEnabled.load() && le > ls;
    bool finished = false;
    int done = 0;

    while (done < numSamples)
    {
        if (looping && (pos >= le || pos < ls))
            pos = ls;

        if (! looping && pos >= end)
        {
            finished = true;
            pos = previewStartSample.load();
            break;
        }

        const int chunk = (int) juce::jmin<int64_t> (numSamples - done, (looping ? le : end) - pos);
        renderPreview (buffer, pos, chunk, start + done);
        pos += chunk;
        done += chunk;
    }

    if (looping && pos >= le) pos = ls;
    // A seek or stop from the editor during this block takes precedence.
    if (previewPlaying.load() && previewSample.compare_exchange_strong (initial, pos) && finished)
        previewPlaying.store (false);
}

void VocalCompAudioProcessor::renderPreview (juce::AudioBuffer<float>& buffer, int64_t timelinePos,
                                             int numSamples, int outStart)
{
    const int audition = auditionTake.load();

    if (audition >= 0)
        compEngine.renderTake (buffer, audition, timelinePos, numSamples, outStart);
    else
        compEngine.render (buffer, timelinePos, numSamples, outStart);

    compEngine.addBacking (buffer, timelinePos, numSamples, outStart);
}

//==============================================================================
void VocalCompAudioProcessor::setPreviewStartPosition (int64_t sample) noexcept
{
    sample = juce::jmax<int64_t> (0, sample);
    previewStartSample.store (sample);

    previewSample.store (sample);
}

void VocalCompAudioProcessor::setPreviewPlaying (bool shouldPlay)
{
    if (shouldPlay)
    {
        const bool looping = loopEnabled.load() && hasLoopRange();
        auto cue = previewStartSample.load();
        if (looping && (cue < loopStart.load() || cue >= loopEnd.load()))
            cue = loopStart.load();
        if (cue >= compEngine.getPlaybackLengthSamples()) cue = 0;
        setPreviewStartPosition (cue);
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

int64_t VocalCompAudioProcessor::getEditPosition() const noexcept
{
    if (hostPlaying.load())
        return playheadSample.load();

    return previewPlaying.load() ? previewSample.load() : previewStartSample.load();
}

void VocalCompAudioProcessor::setLoopRange (int64_t start, int64_t end) noexcept
{
    start = juce::jmax<int64_t> (0, start);
    loopStart.store (start);
    loopEnd.store (juce::jmax (start, end));
}

//==============================================================================
juce::Result VocalCompAudioProcessor::openMixcraftTracks (const std::vector<MixcraftProject::Clip>& clips,
                                                         int vocal, int music)
{
    setPreviewPlaying (false);
    auto result = compEngine.importMixcraftTracks (clips, vocal, music, currentSampleRate);
    if (result.wasOk())
    {
        setAuditionTake (-1);
        setPreviewStartPosition (0);
        setLoopRange (0, 0);
        setLoopEnabled (false);
        compEngine.setTempo (clips.front().bpm > 0 ? clips.front().bpm : hostTempo.load(), hostBeats.load());
        updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    }
    return result;
}

void VocalCompAudioProcessor::importExternalEditorFiles (const juce::Array<juce::File>& files)
{
    const double sr = currentSampleRate > 0.0 ? currentSampleRate : 44100.0;

    // Switching from a Link session to Mixcraft's external-editor flow
    if (session.has_value())
    {
        persistSession();
        session.reset();
        sessionFile = juce::File{};
        startNewExternalEditorComp();
    }

    // Each run of the app is a new comp, unless Mixcraft re-sends a file from the last one
    if (! externalEditorStarted)
    {
        externalEditorStarted = true;

        if (! files.isEmpty() && ! isExternalEditorFile (files.getFirst()))
            startNewExternalEditorComp();
    }

    const int firstNewTake = compEngine.getNumTakes();

    for (const auto& file : files)
    {
        if (! file.existsAsFile() || isExternalEditorFile (file))
            continue;

        findMixcraftProject (file);

        if (shouldBeBacking (file))
        {
            // A clip on a higher lane arrived: the old backing becomes a take
            const auto previous = compEngine.getBacking().file;

            if (compEngine.loadBacking (file, sr) && previous.existsAsFile())
                compEngine.importTake (previous, sr);

            continue;
        }

        compEngine.importTake (file, sr);
    }

    if (compEngine.getNumRegions() == 0)
        sortTakesByLane();

    if (! alignToMixcraftProject (firstNewTake))
        compEngine.applyTimestampAlignment();

    chooseReturnFile();
}

const MixcraftProject::Clip* VocalCompAudioProcessor::findMixcraftClip (const juce::File& file) const
{
    return MixcraftProject::findClip (mixcraftClips, file);
}

bool VocalCompAudioProcessor::shouldBeBacking (const juce::File& file) const
{
    // The first file of a new comp; it hands over if a clip from a higher lane follows
    if (! compEngine.hasBacking())
        return compEngine.getNumTakes() == 0;

    if (compEngine.getNumRegions() > 0)
        return false;

    const auto* clip = findMixcraftClip (file);
    const auto* current = findMixcraftClip (compEngine.getBacking().file);
    return clip != nullptr && current != nullptr && clip->isAbove (*current);
}

void VocalCompAudioProcessor::sortTakesByLane()
{
    const int numTakes = compEngine.getNumTakes();
    std::vector<int> order;

    for (int i = 0; i < numTakes; ++i)
    {
        if (findMixcraftClip (compEngine.getTake (i)->file) == nullptr)
            return;

        order.push_back (i);
    }

    std::stable_sort (order.begin(), order.end(), [this] (int a, int b)
    {
        return findMixcraftClip (compEngine.getTake (a)->file)->isAbove (*findMixcraftClip (compEngine.getTake (b)->file));
    });

    if (! std::is_sorted (order.begin(), order.end()))
        compEngine.reorderTakes (order);
}

void VocalCompAudioProcessor::chooseReturnFile()
{
    // Keep it once comping has started, so Save to DAW always writes the same clip
    if (compEngine.getNumRegions() > 0 && mixcraftReturnFile != juce::File{})
        return;

    // The earliest take, so the written comp starts where that clip does
    const Take* earliest = nullptr;

    for (int i = 0; i < compEngine.getNumTakes(); ++i)
        if (auto* t = compEngine.getTake (i))
            if (earliest == nullptr || t->offsetSamples < earliest->offsetSamples)
                earliest = t;

    mixcraftReturnFile = earliest != nullptr ? earliest->file : juce::File{};
}

bool VocalCompAudioProcessor::isExternalEditorFile (const juce::File& file) const
{
    if (compEngine.getBacking().file == file)
        return true;

    for (int i = 0; i < compEngine.getNumTakes(); ++i)
        if (auto* t = compEngine.getTake (i))
            if (t->file == file)
                return true;

    return false;
}

void VocalCompAudioProcessor::startNewExternalEditorComp()
{
    setPreviewPlaying (false);
    compEngine.clearTakes();
    compEngine.clearBacking();
    compEngine.setSongOffsetSamples (0);
    setPreviewStartPosition (0);
    setLoopRange (0, 0);
    mixcraftReturnFile = juce::File{};
    mixcraftClips.clear();
    mixcraftOriginMs.reset();
}

bool VocalCompAudioProcessor::findMixcraftProject (const juce::File& newFile)
{
    if (! mixcraftClips.empty())
        return true;

    // The backing often lives outside the project folder, so every sent file is a clue
    juce::Array<juce::File> sent;

    if (newFile != juce::File{})
        sent.add (newFile);

    for (int i = 0; i < compEngine.getNumTakes(); ++i)
        sent.add (compEngine.getTake (i)->file);

    if (compEngine.hasBacking())
        sent.add (compEngine.getBacking().file);

    for (const auto& file : sent)
    {
        for (const auto& project : MixcraftProject::projectsNextTo (file))
        {
            auto clips = MixcraftProject::readClips (project);

            if (MixcraftProject::findClip (clips, file) != nullptr)
            {
                mixcraftClips = std::move (clips);
                return true;
            }
        }
    }

    return false;
}

bool VocalCompAudioProcessor::alignToMixcraftProject (int firstNewTake)
{
    const int numTakes = compEngine.getNumTakes();

    if (numTakes == 0 || ! findMixcraftProject())
        return false;

    auto fileStartMs = [this] (const juce::File& file) -> std::optional<double>
    {
        if (const auto* clip = findMixcraftClip (file))
            return clip->fileStartMs();

        return std::nullopt;
    };

    const double samplesPerMs = compEngine.getSampleRate() / 1000.0;

    if (compEngine.getNumRegions() > 0)
    {
        // Already comping: leave the placed takes alone and line new ones up with them
        if (! mixcraftOriginMs.has_value())
            return false;

        for (int i = firstNewTake; i < numTakes; ++i)
            if (const auto ms = fileStartMs (compEngine.getTake (i)->file))
                compEngine.setTakeOffsetSamples (i, (int64_t) std::llround ((*ms - *mixcraftOriginMs) * samplesPerMs));

        return true;
    }

    std::vector<double> starts;

    for (int i = 0; i < numTakes; ++i)
    {
        const auto ms = fileStartMs (compEngine.getTake (i)->file);

        if (! ms.has_value())
            return false;

        starts.push_back (*ms);
    }

    const double origin = *std::min_element (starts.begin(), starts.end());
    double backingStartMs = 0.0;

    if (compEngine.hasBacking())
        backingStartMs = fileStartMs (compEngine.getBacking().file).value_or (0.0);

    std::vector<int64_t> offsets;

    for (const auto ms : starts)
        offsets.push_back ((int64_t) std::llround ((ms - origin) * samplesPerMs));

    compEngine.placeTakes (offsets, (int64_t) std::llround ((origin - backingStartMs) * samplesPerMs));
    mixcraftOriginMs = origin;
    return true;
}

bool VocalCompAudioProcessor::saveCompToMixcraft()
{
    if (mixcraftReturnFile == juce::File{})
        return false;

    if (compEngine.getNumRegions() <= 0)
        return false;

    // Mixcraft drops the edited file back where its clip started, so the
    // render has to begin where that take begins on our timeline.
    int64_t start = 0;

    for (int i = 0; i < compEngine.getNumTakes(); ++i)
        if (auto* t = compEngine.getTake (i))
            if (t->file == mixcraftReturnFile)
                start = t->offsetSamples;

    return compEngine.exportComp (mixcraftReturnFile, start);
}

//==============================================================================
bool VocalCompAudioProcessor::openSession (const juce::File& file)
{
    auto loaded = CompSession::load (file);

    if (! loaded.has_value())
        return false;

    if (session.has_value() && sessionFile != file)
        persistSession();

    const double sr = currentSampleRate > 0.0 ? currentSampleRate : 44100.0;
    const bool hadState = loaded->compState.isValid();

    if (hadState)
    {
        compEngine.fromValueTree (loaded->compState, sr);

        // Drop takes that were deselected in Link since the last edit
        for (int i = compEngine.getNumTakes(); --i >= 0;)
            if (auto* t = compEngine.getTake (i))
                if (! loaded->takes.contains (t->file))
                    compEngine.removeTake (i);
    }
    else
    {
        compEngine.clearTakes();
    }

    for (const auto& f : loaded->takes)
    {
        bool present = false;

        for (int i = 0; i < compEngine.getNumTakes(); ++i)
            if (auto* t = compEngine.getTake (i))
                present = present || t->file == f;

        if (! present && f.existsAsFile())
            compEngine.importTake (f, sr);
    }

    if (loaded->backing.existsAsFile() && loaded->backing != compEngine.getBacking().file)
        compEngine.loadBacking (loaded->backing, sr);

    compEngine.setSongOffsetSamples ((int64_t) std::llround (loaded->songOffsetSec * sr));

    if (loaded->bpm > 0.0)
        compEngine.setTempo (loaded->bpm, loaded->timeSigNumerator);

    if (! hadState && loaded->songOffsetSec == 0.0)
        compEngine.applyTimestampAlignment();

    if (loaded->returnFile == juce::File{})
        loaded->returnFile = file.getSiblingFile (file.getFileNameWithoutExtension() + " - comp.wav");

    session = std::move (loaded);
    sessionFile = file;
    mixcraftReturnFile = juce::File{};
    persistSession();
    return true;
}

void VocalCompAudioProcessor::persistSession()
{
    if (! session.has_value())
        return;

    const double sr = juce::jmax (1.0, compEngine.getSampleRate());
    session->compState = compEngine.toValueTree();
    session->songOffsetSec = (double) compEngine.getSongOffsetSamples() / sr;
    session->bpm = compEngine.getBpm();
    session->timeSigNumerator = compEngine.getTimeSigNumerator();

    session->takes.clear();
    for (int i = 0; i < compEngine.getNumTakes(); ++i)
        if (auto* t = compEngine.getTake (i))
            session->takes.add (t->file);

    session->backing = compEngine.getBacking().file;
    session->save (sessionFile);
}

bool VocalCompAudioProcessor::saveCompToSession()
{
    if (! session.has_value() || compEngine.getNumRegions() <= 0)
        return false;

    // Pad with silence back to song start so the file drops in at 0:00
    if (! compEngine.exportComp (session->returnFile, -compEngine.getSongOffsetSamples()))
        return false;

    ++session->compVersion;
    session->compWrittenAt = juce::Time::getCurrentTime().toString (true, true, true, true);
    persistSession();
    return true;
}

VocalCompAudioProcessor::SaveTarget VocalCompAudioProcessor::getSaveTarget() const
{
    if (session.has_value())
        return SaveTarget::linkSession;

    if (hasMixcraftReturnFile())
        return SaveTarget::mixcraftExternalEditor;

    if (wrapperType == wrapperType_VST3)
        return SaveTarget::insert;

    return SaveTarget::none;
}

//==============================================================================
void VocalCompAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = compEngine.toValueTree();
    tree.setProperty ("cueSeconds", (double) getPreviewStartPosition() / currentSampleRate, nullptr);
    tree.setProperty ("loopIn", (double) getLoopStart() / currentSampleRate, nullptr);
    tree.setProperty ("loopOut", (double) getLoopEnd() / currentSampleRate, nullptr);
    tree.setProperty ("loopOn", isLoopEnabled(), nullptr);
    tree.setProperty ("sessionFile", sessionFile.getFullPathName(), nullptr);
    tree.setProperty ("mixcraftReturnFile", mixcraftReturnFile.getFullPathName(), nullptr);

    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, destData);
}

void VocalCompAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        compEngine.fromValueTree (tree, currentSampleRate > 0.0 ? currentSampleRate : 44100.0);

        setPreviewPlaying (false);
        const auto toSamples = [&] (const char* property) {
            return juce::jlimit<int64_t> (0, compEngine.getPlaybackLengthSamples(),
                std::llround ((double) tree.getProperty (property, 0.0) * currentSampleRate));
        };
        setPreviewStartPosition (toSamples ("cueSeconds"));
        setLoopRange (toSamples ("loopIn"), toSamples ("loopOut"));
        setLoopEnabled (hasLoopRange() && (bool) tree.getProperty ("loopOn", false));
        const juce::String sessionPath = tree.getProperty ("sessionFile").toString();
        const juce::String returnPath = tree.getProperty ("mixcraftReturnFile").toString();

        if (sessionPath.isNotEmpty() && juce::File (sessionPath).existsAsFile())
        {
            sessionFile = juce::File (sessionPath);
            session = CompSession::load (sessionFile);
        }

        if (returnPath.isNotEmpty())
            mixcraftReturnFile = juce::File (returnPath);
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
