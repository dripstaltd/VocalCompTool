#include "AraCompDocument.h"

namespace
{
    constexpr int archiveMagic = 0x56434152; // "VCAR"
    constexpr int archiveVersion = 1;
    constexpr size_t maxUndoSteps = 100;

    vcara::Span songSpanOf (const juce::ARAPlaybackRegion& region)
    {
        return { region.getStartInPlaybackTime(), region.getEndInPlaybackTime() };
    }

    /** Song time minus modification time for a region (no time-stretch). */
    double songOffsetOf (const juce::ARAPlaybackRegion& region)
    {
        return region.getStartInPlaybackTime() - region.getStartInAudioModificationTime();
    }

    //==============================================================================
    class SharedReadThread final : public juce::TimeSliceThread
    {
    public:
        SharedReadThread() : juce::TimeSliceThread ("Vocal Comp ARA sample reader")
        {
            startThread (Priority::high);
        }
    };

    //==============================================================================
    /** Plays this track's clips, but only where the comp uses them (with crossfades). */
    class CompPlaybackRenderer final : public juce::ARAPlaybackRenderer
    {
    public:
        CompPlaybackRenderer (ARA::PlugIn::DocumentController* dc, VocalCompDocumentController& c)
            : juce::ARAPlaybackRenderer (dc), controller (c) {}

        void prepareToPlay (double newSampleRate, int maximumSamplesPerBlock, int numChannelsIn,
                            juce::AudioProcessor::ProcessingPrecision, AlwaysNonRealtime alwaysNonRealtime) override
        {
            sampleRate = newSampleRate;
            maxSamples = maximumSamplesPerBlock;
            numChannels = numChannelsIn;
            temp.setSize (juce::jmax (1, numChannels), maxSamples);
            gains.assign ((size_t) maxSamples, 0.0f);
            upcoming.clear();
            upcoming.reserve (getPlaybackRegions().size());
            usedSources.clear();
            usedSources.reserve (getPlaybackRegions().size());

            readers.clear();

            for (auto* region : getPlaybackRegions())
            {
                auto* source = region->getAudioModification()->getAudioSource();

                if (readers.count (source) != 0)
                    continue;

                auto reader = std::make_unique<juce::ARAAudioSourceReader> (source);
                Reader entry;

                if (alwaysNonRealtime == AlwaysNonRealtime::no)
                {
                    auto buffered = std::make_unique<juce::BufferingAudioReader> (reader.release(), *readThread,
                                                                                  juce::jmax (4 * maxSamples, juce::roundToInt (2.0 * sampleRate)));
                    entry.buffered = buffered.get();
                    entry.reader = std::move (buffered);
                }
                else
                {
                    entry.reader = std::move (reader);
                }

                readers.emplace (source, std::move (entry));
            }
        }

        void releaseResources() override
        {
            readers.clear();
        }

        bool processBlock (juce::AudioBuffer<float>& buffer,
                           juce::AudioProcessor::Realtime realtime,
                           const juce::AudioPlayHead::PositionInfo& positionInfo) noexcept override
        {
            buffer.clear();

            const auto lock = controller.getProcessingLock();

            if (! lock.isLocked() || ! positionInfo.getIsPlaying() || maxSamples <= 0)
                return true;

            auto position = positionInfo.getTimeInSamples();

            if (! position.hasValue())
                if (const auto seconds = positionInfo.getTimeInSeconds())
                    position = (juce::int64) std::llround (*seconds * sampleRate);

            const auto songPosition = position.orFallback (0);

            // Hosts may send bigger blocks than announced: render them in pieces.
            for (int done = 0; done < buffer.getNumSamples();)
            {
                const int n = juce::jmin (maxSamples, buffer.getNumSamples() - done);
                renderChunk (buffer, done, n, songPosition + done, realtime);
                done += n;
            }

            return true;
        }

        using juce::ARAPlaybackRenderer::processBlock;

    private:
        void renderChunk (juce::AudioBuffer<float>& buffer, int bufferOffset, int numSamples,
                          juce::int64 blockStart, juce::AudioProcessor::Realtime realtime) noexcept
        {
            const juce::Range<juce::int64> block (blockStart, blockStart + numSamples);
            const auto* auditionTake = controller.audition.load();
            const auto half = (juce::int64) std::llround (controller.crossfadeMs.load() * 0.0005 * sampleRate);
            const auto lookAhead = (juce::int64) std::llround (0.5 * sampleRate);
            const int channels = juce::jmin (buffer.getNumChannels(), temp.getNumChannels());
            upcoming.clear();
            usedSources.clear();

            for (auto* region : getPlaybackRegions())
            {
                auto* modification = region->getAudioModification<CompModification>();
                auto* source = modification->getAudioSource();
                const auto it = readers.find (source);

                if (it == readers.end())
                    continue;

                if (! juce::approximatelyEqual (source->getSampleRate(), sampleRate))
                {
                    controller.sampleRateMismatch = true;
                    continue;
                }

                auto& reader = it->second;

                if (reader.buffered != nullptr)
                    reader.buffered->setReadTimeout (realtime == juce::AudioProcessor::Realtime::no ? 100 : 0);

                const auto regionRange = region->getSampleRange (sampleRate);
                const auto render = block.getIntersectionWith (regionRange);

                if (render.isEmpty())
                {
                    if (reader.buffered != nullptr && regionRange.getStart() >= block.getEnd()
                        && regionRange.getStart() - block.getEnd() < lookAhead && upcoming.size() < upcoming.capacity())
                        upcoming.push_back (region);

                    continue;
                }

                if (usedSources.size() < usedSources.capacity())
                    usedSources.push_back (source);

                const int startInBlock = (int) (render.getStart() - blockStart);
                const int length = (int) render.getLength();
                auto* gain = gains.data();
                std::fill (gain, gain + numSamples, 0.0f);

                if (auditionTake != nullptr)
                {
                    if (region->getRegionSequence() == auditionTake)
                        std::fill (gain + startInBlock, gain + startInBlock + length, 1.0f);
                }
                else
                {
                    const auto offset = songOffsetOf (*region);

                    for (const auto& span : modification->active)
                        vcara::accumulateEnvelope (gain, numSamples, blockStart,
                                                   std::llround ((span.start + offset) * sampleRate),
                                                   std::llround ((span.end + offset) * sampleRate),
                                                   half);
                }

                const bool audible = juce::FloatVectorOperations::findMaximum (gain + startInBlock, length) > 0.0f;

                // Offline there is nothing to keep warm, so silent parts are skipped.
                if (! audible && reader.buffered == nullptr)
                    continue;

                // Realtime reads continue through unused parts so a take switching in later is already buffered.
                const auto startInSource = render.getStart() - regionRange.getStart()
                                         + region->getStartInAudioModificationSamples();

                if (! reader.reader->read (&temp, startInBlock, length, startInSource, true, true) || ! audible)
                    continue;

                for (int ch = 0; ch < channels; ++ch)
                    juce::FloatVectorOperations::addWithMultiply (buffer.getWritePointer (ch, bufferOffset + startInBlock),
                                                                  temp.getReadPointer (ch, startInBlock),
                                                                  gain + startInBlock,
                                                                  length);
            }

            // A clip is about to start: point its background reader at it so the first samples are ready,
            // unless the same audio is playing right now (the reader follows one position at a time).
            for (auto* region : upcoming)
            {
                auto* source = region->getAudioModification()->getAudioSource();

                if (std::find (usedSources.begin(), usedSources.end(), source) == usedSources.end())
                    readers.find (source)->second.reader->read (&temp, 0, 1, region->getStartInAudioModificationSamples(), true, true);
            }
        }

        struct Reader
        {
            std::unique_ptr<juce::AudioFormatReader> reader;
            juce::BufferingAudioReader* buffered = nullptr;
        };

        VocalCompDocumentController& controller;
        juce::SharedResourcePointer<SharedReadThread> readThread;
        std::map<juce::ARAAudioSource*, Reader> readers;
        juce::AudioBuffer<float> temp;
        std::vector<float> gains;
        std::vector<juce::ARAPlaybackRegion*> upcoming;
        std::vector<juce::ARAAudioSource*> usedSources;
        double sampleRate = 44100.0;
        int maxSamples = 0;
        int numChannels = 2;
    };
}

//==============================================================================
CompModification::CompModification (juce::ARAAudioSource* source,
                                    ARA::ARAAudioModificationHostRef hostRef,
                                    const juce::ARAAudioModification* optionalModificationToClone)
    : juce::ARAAudioModification (source, hostRef, optionalModificationToClone)
{
    if (auto* other = static_cast<const CompModification*> (optionalModificationToClone))
    {
        active = other->active;
        initialised = other->initialised;
    }
}

//==============================================================================
VocalCompDocumentController::~VocalCompDocumentController()
{
    cancelPendingUpdate();
}

juce::Colour VocalCompDocumentController::paletteColour (int index)
{
    static const juce::Colour colours[] = {
        juce::Colour (0xff4fc3f7), juce::Colour (0xffff8a65), juce::Colour (0xff81c784), juce::Colour (0xffffd54f),
        juce::Colour (0xffce93d8), juce::Colour (0xff4db6ac), juce::Colour (0xffef9a9a), juce::Colour (0xff90caf9)
    };

    return colours[(size_t) juce::jmax (0, index) % std::size (colours)];
}

std::vector<juce::ARARegionSequence*> VocalCompDocumentController::getTakes()
{
    auto takes = getDocument()->getRegionSequences();
    std::stable_sort (takes.begin(), takes.end(), [] (auto* a, auto* b) { return a->getOrderIndex() < b->getOrderIndex(); });
    return takes;
}

juce::String VocalCompDocumentController::getTakeName (juce::ARARegionSequence& take, int index) const
{
    return juce::convertOptionalARAString (take.getName(), "Take " + juce::String (index + 1));
}

juce::Colour VocalCompDocumentController::getTakeColour (juce::ARARegionSequence&, int index) const
{
    // Host track colours are often identical (or unset) across takes, so the palette keeps takes distinguishable.
    return paletteColour (index);
}

vcara::SpanList VocalCompDocumentController::getActiveSongSpans (juce::ARAPlaybackRegion& region) const
{
    const auto* modification = region.getAudioModification<CompModification>();
    return vcara::intersect (vcara::shifted (modification->active, songOffsetOf (region)), songSpanOf (region));
}

std::vector<vcara::Segment> VocalCompDocumentController::getCompSegments()
{
    std::vector<vcara::Segment> segments;
    const auto takes = getTakes();

    for (int i = 0; i < (int) takes.size(); ++i)
        for (auto* region : takes[(size_t) i]->getPlaybackRegions())
            for (const auto& span : getActiveSongSpans (*region))
                segments.push_back ({ span, i });

    std::sort (segments.begin(), segments.end(), [] (const auto& a, const auto& b) { return a.span.start < b.span.start; });
    return segments;
}

double VocalCompDocumentController::getSongStart()
{
    double start = -1.0;

    for (auto* take : getDocument()->getRegionSequences())
        for (auto* region : take->getPlaybackRegions())
            start = start < 0.0 ? region->getStartInPlaybackTime() : juce::jmin (start, region->getStartInPlaybackTime());

    return juce::jmax (0.0, start);
}

double VocalCompDocumentController::getSongEnd()
{
    double end = 0.0;

    for (auto* take : getDocument()->getRegionSequences())
        for (auto* region : take->getPlaybackRegions())
            end = juce::jmax (end, region->getEndInPlaybackTime());

    return end;
}

juce::ARAMusicalContext* VocalCompDocumentController::getMusicalContext()
{
    for (auto* take : getTakes())
        if (auto* context = take->getMusicalContext())
            return context;

    const auto& contexts = getDocument()->getMusicalContexts();
    return contexts.empty() ? nullptr : contexts.front();
}

int VocalCompDocumentController::getTakeIndexAt (double songTime)
{
    const auto segments = getCompSegments();
    const auto index = vcara::segmentAt (segments, songTime);
    return index < 0 ? -1 : segments[(size_t) index].take;
}

juce::ARAPlaybackRegion* VocalCompDocumentController::getClipAt (juce::ARARegionSequence& take, double songTime) const
{
    for (auto* region : take.getPlaybackRegions())
        if (songSpanOf (*region).contains (songTime))
            return region;

    return nullptr;
}

bool VocalCompDocumentController::takeHasAudioAt (juce::ARARegionSequence& take, double songTime) const
{
    return getClipAt (take, songTime) != nullptr;
}

//==============================================================================
bool VocalCompDocumentController::applyEdit (const juce::String& what, const std::function<void()>& edit)
{
    auto before = takeSnapshot();

    {
        const juce::ScopedWriteLock sl (processLock);
        edit();
    }

    if (takeSnapshot() == before)
        return false;

    undoStack.push_back ({ std::move (before), what });
    redoStack.clear();

    if (undoStack.size() > maxUndoSteps)
        undoStack.erase (undoStack.begin());

    setLastAction (what);
    notifyCompChanged();
    return true;
}

void VocalCompDocumentController::applyToClips (const vcara::SpanList& targets, juce::ARARegionSequence* winner)
{
    for (auto* sequence : getDocument()->getRegionSequences())
    {
        for (auto* region : sequence->getPlaybackRegions())
        {
            auto* modification = region->getAudioModification<CompModification>();
            const auto offset = songOffsetOf (*region);

            for (const auto& target : targets)
            {
                for (const auto& part : vcara::intersect ({ target }, songSpanOf (*region)))
                {
                    const vcara::Span inClip { part.start - offset, part.end - offset };

                    modification->active = sequence == winner ? vcara::unite (modification->active, inClip)
                                                              : vcara::subtract (modification->active, inClip);
                    modification->initialised = true;
                }
            }
        }
    }
}

bool VocalCompDocumentController::assignRange (juce::ARARegionSequence& take, vcara::Span songSpan)
{
    if (songSpan.isEmpty())
        return false;

    // Only where the chosen take actually has audio, so choosing never creates silence.
    vcara::SpanList targets;

    for (auto* region : take.getPlaybackRegions())
        for (const auto& s : vcara::intersect ({ songSpanOf (*region) }, songSpan))
            targets = vcara::unite (targets, s);

    if (targets.empty())
        return false;

    const auto takes = getTakes();
    const auto index = (int) std::distance (takes.begin(), std::find (takes.begin(), takes.end(), &take));
    const vcara::Span shown { targets.front().start, targets.back().end };

    return applyEdit ("Take " + juce::String (index + 1) + " now plays " + formatSongSpan (shown),
                      [&] { applyToClips (targets, &take); });
}

bool VocalCompDocumentController::assignBitAt (juce::ARARegionSequence& take, double songTime)
{
    if (auto* region = getClipAt (take, songTime))
        return assignRange (take, vcara::bitAround (getCompSegments(), songTime, songSpanOf (*region)));

    return false;
}

bool VocalCompDocumentController::assignTakeAt (int takeIndex, double songTime)
{
    const auto takes = getTakes();

    if (! juce::isPositiveAndBelow (takeIndex, (int) takes.size()))
        return false;

    return assignRange (*takes[(size_t) takeIndex],
                        vcara::bitAround (getCompSegments(), songTime, { 0.0, juce::jmax (songTime + 1.0, getSongEnd()) }));
}

bool VocalCompDocumentController::cycleTakeAt (double songTime, int direction)
{
    const auto takes = getTakes();
    const int next = vcara::cycleTake (getTakeIndexAt (songTime), (int) takes.size(), direction,
                                       [&] (int i) { return takeHasAudioAt (*takes[(size_t) i], songTime); });

    return next >= 0 && assignTakeAt (next, songTime);
}

bool VocalCompDocumentController::silenceRange (vcara::Span songSpan)
{
    if (songSpan.isEmpty())
        return false;

    return applyEdit ("Silence from " + formatSongSpan (songSpan), [&] { applyToClips ({ songSpan }, nullptr); });
}

bool VocalCompDocumentController::silenceBitAt (double songTime)
{
    const auto segments = getCompSegments();
    const auto index = vcara::segmentAt (segments, songTime);
    return index >= 0 && silenceRange (segments[(size_t) index].span);
}

bool VocalCompDocumentController::moveEdge (double edge, double to)
{
    const auto move = vcara::planEdgeMove (getCompSegments(), edge, to);

    if (move.span.isEmpty())
        return false;

    const auto takes = getTakes();

    if (juce::isPositiveAndBelow (move.take, (int) takes.size()))
        return assignRange (*takes[(size_t) move.take], move.span);

    return silenceRange (move.span);
}

bool VocalCompDocumentController::resetComp()
{
    return applyEdit ("Start again: the top take plays everywhere", [this]
    {
        for (auto* modification : getAllModifications())
        {
            modification->active.clear();
            modification->initialised = false;
        }

        initialiseNewClips();
    });
}

//==============================================================================
std::vector<CompModification*> VocalCompDocumentController::getAllModifications()
{
    std::vector<CompModification*> result;

    for (auto* source : getDocument()->getAudioSources())
        for (auto* modification : source->getAudioModifications<CompModification>())
            result.push_back (modification);

    return result;
}

VocalCompDocumentController::Snapshot VocalCompDocumentController::takeSnapshot()
{
    Snapshot snapshot;

    for (auto* modification : getAllModifications())
        snapshot[modification->getPersistentID()] = { modification->initialised, modification->active };

    return snapshot;
}

void VocalCompDocumentController::restoreSnapshot (const Snapshot& snapshot)
{
    const juce::ScopedWriteLock sl (processLock);

    for (auto* modification : getAllModifications())
    {
        const auto it = snapshot.find (modification->getPersistentID());

        if (it != snapshot.end())
        {
            modification->initialised = it->second.initialised;
            modification->active = it->second.active;
        }
    }
}

bool VocalCompDocumentController::undo()
{
    if (undoStack.empty())
        return false;

    auto entry = std::move (undoStack.back());
    undoStack.pop_back();
    redoStack.push_back ({ takeSnapshot(), entry.what });
    restoreSnapshot (entry.clips);
    setLastAction ("Undo: " + entry.what);
    notifyCompChanged();
    return true;
}

bool VocalCompDocumentController::redo()
{
    if (redoStack.empty())
        return false;

    auto entry = std::move (redoStack.back());
    redoStack.pop_back();
    undoStack.push_back ({ takeSnapshot(), entry.what });
    restoreSnapshot (entry.clips);
    setLastAction ("Redo: " + entry.what);
    notifyCompChanged();
    return true;
}

void VocalCompDocumentController::setLastAction (const juce::String& what)
{
    lastAction = what;
    ++editCount;
}

bool VocalCompDocumentController::initialiseNewClips()
{
    const auto takes = getTakes();
    vcara::SpanList covered;

    for (auto* take : takes)
        for (auto* region : take->getPlaybackRegions())
            if (region->getAudioModification<CompModification>()->initialised)
                for (const auto& s : getActiveSongSpans (*region))
                    covered = vcara::unite (covered, s);

    bool changed = false;
    const juce::ScopedWriteLock sl (processLock);

    // Top take first: a new clip plays wherever nothing else is chosen yet.
    for (auto* take : takes)
    {
        for (auto* region : take->getPlaybackRegions())
        {
            auto* modification = region->getAudioModification<CompModification>();

            if (modification->initialised)
                continue;

            const auto gaps = vcara::complement (covered, songSpanOf (*region));
            modification->active = vcara::shifted (gaps, -songOffsetOf (*region));
            modification->initialised = true;

            for (const auto& g : gaps)
                covered = vcara::unite (covered, g);

            changed = true;
        }
    }

    return changed;
}

void VocalCompDocumentController::notifyCompChanged()
{
    for (auto* take : getDocument()->getRegionSequences())
        for (auto* region : take->getPlaybackRegions())
            region->notifyContentChanged (juce::ARAContentUpdateScopes::samplesAreAffected(), true);

    sendChangeMessage();
}

void VocalCompDocumentController::handleAsyncUpdate()
{
    sendChangeMessage();
}

//==============================================================================
void VocalCompDocumentController::setCrossfadeMs (float ms)
{
    crossfadeMs = juce::jlimit (0.0f, 200.0f, ms);

    for (auto* take : getDocument()->getRegionSequences())
        for (auto* region : take->getPlaybackRegions())
            region->notifyContentChanged (juce::ARAContentUpdateScopes::samplesAreAffected(), true);
}

void VocalCompDocumentController::setAudition (juce::ARARegionSequence* take)
{
    audition = take;
    sendChangeMessage();
}

bool VocalCompDocumentController::hasHostTransport()
{
    return getDocumentController()->getHostPlaybackController() != nullptr;
}

void VocalCompDocumentController::requestPlay (bool shouldPlay)
{
    if (auto* transport = getDocumentController()->getHostPlaybackController())
    {
        if (shouldPlay)
            transport->requestStartPlayback();
        else
            transport->requestStopPlayback();
    }
}

void VocalCompDocumentController::requestPosition (double songTime)
{
    if (auto* transport = getDocumentController()->getHostPlaybackController())
        transport->requestSetPlaybackPosition (juce::jmax (0.0, songTime));
}

void VocalCompDocumentController::requestLoop (vcara::Span songSpan)
{
    if (auto* transport = getDocumentController()->getHostPlaybackController())
    {
        transport->requestSetCycleRange (songSpan.start, songSpan.length());
        transport->requestEnableCycle (true);
    }
}

void VocalCompDocumentController::requestLoopOff()
{
    if (auto* transport = getDocumentController()->getHostPlaybackController())
        transport->requestEnableCycle (false);
}

//==============================================================================
void VocalCompDocumentController::willBeginEditing (juce::ARADocument*)
{
    processLock.enterWrite();
}

void VocalCompDocumentController::didEndEditing (juce::ARADocument*)
{
    // New clips must know what they play before the host renders (it may bounce right away).
    const bool changed = initialiseNewClips();
    processLock.exitWrite();

    if (changed)
        for (auto* take : getDocument()->getRegionSequences())
            for (auto* region : take->getPlaybackRegions())
                region->notifyContentChanged (juce::ARAContentUpdateScopes::samplesAreAffected(), true);

    triggerAsyncUpdate();
}

void VocalCompDocumentController::willDestroyRegionSequence (juce::ARARegionSequence* sequence)
{
    if (audition.load() == sequence)
        audition = nullptr;
}

void VocalCompDocumentController::didEnableAudioSourceSamplesAccess (juce::ARAAudioSource*, bool)
{
    triggerAsyncUpdate();
}

juce::ARAAudioModification* VocalCompDocumentController::doCreateAudioModification (juce::ARAAudioSource* audioSource,
                                                                                   ARA::ARAAudioModificationHostRef hostRef,
                                                                                   const juce::ARAAudioModification* optionalModificationToClone) noexcept
{
    return new CompModification (audioSource, hostRef, optionalModificationToClone);
}

juce::ARAPlaybackRenderer* VocalCompDocumentController::doCreatePlaybackRenderer() noexcept
{
    return new CompPlaybackRenderer (getDocumentController(), *this);
}

//==============================================================================
bool VocalCompDocumentController::doStoreObjectsToStream (juce::ARAOutputStream& output,
                                                          const juce::ARAStoreObjectsFilter* filter) noexcept
{
    const auto& modifications = filter->getAudioModificationsToStore<CompModification>();

    bool ok = output.writeInt (archiveMagic)
           && output.writeInt (archiveVersion)
           && output.writeFloat (crossfadeMs.load())
           && output.writeInt64 ((juce::int64) modifications.size());

    for (const auto* modification : modifications)
    {
        if (! ok)
            break;

        ok = output.writeString (juce::String::fromUTF8 (modification->getPersistentID().c_str()))
          && output.writeBool (modification->initialised)
          && output.writeInt ((int) modification->active.size());

        for (const auto& span : modification->active)
            ok = ok && output.writeDouble (span.start) && output.writeDouble (span.end);
    }

    return ok;
}

bool VocalCompDocumentController::doRestoreObjectsFromStream (juce::ARAInputStream& input,
                                                              const juce::ARARestoreObjectsFilter* filter) noexcept
{
    if (input.readInt() != archiveMagic || input.readInt() > archiveVersion)
        return false;

    const auto fade = input.readFloat();

    if (filter->shouldRestoreDocumentData())
        crossfadeMs = juce::jlimit (0.0f, 200.0f, fade);

    const auto count = input.readInt64();

    for (juce::int64 i = 0; i < count && ! input.failed(); ++i)
    {
        const auto id = input.readString();
        const bool initialised = input.readBool();
        const int numSpans = input.readInt();

        vcara::SpanList spans;

        for (int s = 0; s < numSpans && ! input.failed(); ++s)
        {
            const auto start = input.readDouble();
            const auto end = input.readDouble();
            spans.push_back ({ start, end });
        }

        if (auto* modification = filter->getAudioModificationToRestoreStateWithID<CompModification> (id.toRawUTF8()))
        {
            const juce::ScopedWriteLock sl (processLock);
            vcara::normalise (spans);
            modification->active = std::move (spans);
            modification->initialised = initialised;
        }
    }

    triggerAsyncUpdate();
    return ! input.failed();
}
