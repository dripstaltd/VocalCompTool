#include "CompEngine.h"
#include <map>
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    constexpr int64_t minRegionLength = 64;
}

//==============================================================================
CompEngine::CompEngine()
{
    formatManager.registerBasicFormats();
}

juce::Colour CompEngine::laneColour (int index) noexcept
{
    // Mixcraft track colours; MixcraftStyle::clipColours has the matching clip body shades
    static const juce::Colour colours[numLaneColours] = {
        juce::Colour (0xffeebb11), // yellow
        juce::Colour (0xff218142), // green
        juce::Colour (0xff2a6fd0), // blue
        juce::Colour (0xff7d2a8f), // purple
        juce::Colour (0xffc0392b), // red
        juce::Colour (0xffe07020), // orange
        juce::Colour (0xff16a08a), // teal
        juce::Colour (0xffd04a88)  // pink
    };

    return colours[juce::jlimit (0, numLaneColours - 1, index % numLaneColours)];
}

//==============================================================================
bool CompEngine::readAudioFile (const juce::File& file, double targetSampleRate, bool mixToMono,
                                juce::AudioBuffer<float>& dest, double& sourceRate, int64_t& timeRef)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));

    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    sourceRate = reader->sampleRate;
    const double workRate = targetSampleRate > 0.0 ? targetSampleRate : sourceRate;
    const double toWork = workRate / sourceRate;

    timeRef = -1;
    const auto& meta = reader->metadataValues;

    if (meta.containsKey (juce::WavAudioFormat::bwavTimeReference))
    {
        const auto tr = meta[juce::WavAudioFormat::bwavTimeReference].getLargeIntValue();

        if (tr >= 0)
            timeRef = (int64_t) std::llround ((double) tr * toWork);
    }

    const auto numSourceSamples = (int) reader->lengthInSamples;
    const int numSourceChannels = (int) juce::jmax (1u, reader->numChannels);

    juce::AudioBuffer<float> source (numSourceChannels, numSourceSamples);
    if (! reader->read (&source, 0, numSourceSamples, 0, true, true)) return false;

    const int outChannels = mixToMono ? 1 : 2;
    juce::AudioBuffer<float> mixed (outChannels, numSourceSamples);
    mixed.clear();

    if (mixToMono)
    {
        for (int ch = 0; ch < numSourceChannels; ++ch)
            mixed.addFrom (0, 0, source, ch, 0, numSourceSamples, 1.0f / (float) numSourceChannels);
    }
    else
    {
        mixed.copyFrom (0, 0, source, 0, 0, numSourceSamples);
        mixed.copyFrom (1, 0, source, juce::jmin (1, numSourceChannels - 1), 0, numSourceSamples);
    }

    if (std::abs (workRate - sourceRate) > 1.0)
    {
        const double ratio = sourceRate / workRate;
        const int destLen = juce::jmax (1, (int) std::llround ((double) numSourceSamples / ratio));
        dest.setSize (outChannels, destLen);
        dest.clear();

        for (int ch = 0; ch < outChannels; ++ch)
        {
            juce::LagrangeInterpolator interpolator;
            interpolator.process (ratio, mixed.getReadPointer (ch), dest.getWritePointer (ch), destLen);
        }
    }
    else
    {
        dest = std::move (mixed);
    }

    return true;
}

// Each lane stores its clip recipe in the plug-in state. Reopening the song
// needs only the original recordings, even if the .mx9 has since changed.
bool CompEngine::assembleLane (const juce::ValueTree& lane, double rate, bool mono,
                               juce::AudioBuffer<float>& audio)
{
    auto samples = [rate] (double ms) { return std::llround (ms * rate / 1000.0); };
    int length = 0;
    for (const auto& clip : lane)
    {
        const double start = clip["startMs"], duration = clip["lengthMs"], trim = clip["offsetMs"];
        if (! MixcraftProject::detail::isSaneTime (start) || ! MixcraftProject::detail::isSaneTime (duration)
            || ! MixcraftProject::detail::isSaneTime (trim) || samples (start + duration) > 0x1fffffff)
            return false;
        length = juce::jmax (length, (int) (samples (start) + samples (duration)));
    }
    if (length <= 0) return false;
    audio.setSize (mono ? 1 : 2, length);
    audio.clear();
    for (const auto& clip : lane)
    {
        juce::AudioBuffer<float> decoded;
        double sourceRate = 0;
        int64_t ref = -1;
        if (! readAudioFile (juce::File (clip["path"].toString()), rate, mono, decoded, sourceRate, ref))
            return false;
        const auto skip = samples (clip["offsetMs"]);
        if (skip >= decoded.getNumSamples()) return false;
        const int count = (int) std::min (samples (clip["lengthMs"]), decoded.getNumSamples() - skip);
        for (int ch = 0; ch < audio.getNumChannels(); ++ch)
            audio.addFrom (ch, (int) samples (clip["startMs"]), decoded, ch, (int) skip, count);
    }
    return true;
}

juce::Result CompEngine::importMixcraftTracks (const std::vector<MixcraftProject::Clip>& clips,
                                               int vocalTrack, int backingTrack, double rate)
{
    if (vocalTrack == backingTrack || rate <= 0)
        return juce::Result::fail ("Choose separate vocal and backing tracks.");

    std::map<int, Take> lanes;
    BackingTrack reference;
    for (const auto& c : clips)
    {
        if ((c.track != vocalTrack && c.track != backingTrack) || c.lengthMs <= 0) continue;
        if (! c.file.existsAsFile()) return juce::Result::fail ("Missing audio file: " + c.file.getFullPathName());
        auto& lane = c.track == backingTrack ? reference.arrangement : lanes[c.lane].arrangement;
        if (! lane.isValid()) lane = juce::ValueTree ("LANE");
        juce::ValueTree item ("CLIP");
        item.setProperty ("path", c.file.getFullPathName(), nullptr);
        item.setProperty ("startMs", c.startMs, nullptr);
        item.setProperty ("offsetMs", c.offsetMs, nullptr);
        item.setProperty ("lengthMs", c.lengthMs, nullptr);
        lane.appendChild (item, nullptr);

        if (c.track == backingTrack)
            reference.file = c.file;
        else
        {
            auto& t = lanes[c.lane];
            t.name = c.trackName + " " + juce::String (c.lane + 1);
            t.file = c.file;
            t.colour = laneColour (0);
            t.sourceSampleRate = rate;
        }
    }

    if (lanes.empty() || ! assembleLane (reference.arrangement, rate, false, reference.audio))
        return juce::Result::fail ("Check the backing and vocal track choices and source files.");

    std::vector<Take> prepared;
    for (auto& entry : lanes)
    {
        auto& t = entry.second;
        if (! assembleLane (t.arrangement, rate, true, t.audio))
            return juce::Result::fail ("Cannot read lane " + t.name);
        prepared.push_back (std::move (t));
    }
    {
        const juce::ScopedLock sl (renderLock);
        takes.swap (prepared);
        backing = std::move (reference);
        sampleRate = rate;
        songOffsetSamples.store (0);
        regions.clear();
        clearHistory();
    }
    notifyChanged();
    return juce::Result::ok();
}

bool CompEngine::importTake (const juce::File& file, double targetSampleRate)
{
    Take take;
    take.name = file.getFileNameWithoutExtension();
    take.file = file;
    take.colour = laneColour (0);   // lanes of one Mixcraft track share its colour

    if (! readAudioFile (file, targetSampleRate, true, take.audio, take.sourceSampleRate, take.timeReference))
        return false;

    {
        const juce::ScopedLock sl (renderLock);
        sampleRate = targetSampleRate > 0.0 ? targetSampleRate : take.sourceSampleRate;
        takes.push_back (std::move (take));
        clearHistory();
    }

    notifyChanged();
    return true;
}

void CompEngine::removeTake (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) takes.size()))
        return;

    {
        const juce::ScopedLock sl (renderLock);
        takes.erase (takes.begin() + index);

        // Drop regions that referenced the removed take; shift higher indices down
        std::vector<CompRegion> kept;
        kept.reserve (regions.size());

        for (auto r : regions)
        {
            if (r.takeIndex == index)
                continue;

            if (r.takeIndex > index)
                --r.takeIndex;

            kept.push_back (r);
        }

        regions = std::move (kept);
        clearHistory();
    }

    notifyChanged();
}

void CompEngine::reorderTakes (const std::vector<int>& order)
{
    if (order.size() != takes.size() || ! regions.empty())
        return;

    std::vector<bool> used (takes.size(), false);

    for (const auto i : order)
    {
        if (! juce::isPositiveAndBelow (i, (int) takes.size()) || used[(size_t) i])
            return;

        used[(size_t) i] = true;
    }

    {
        const juce::ScopedLock sl (renderLock);
        std::vector<Take> sorted;
        sorted.reserve (takes.size());

        for (const auto i : order)
            sorted.push_back (std::move (takes[(size_t) i]));

        takes = std::move (sorted);
    }

    notifyChanged();
}

void CompEngine::clearTakes()
{
    {
        const juce::ScopedLock sl (renderLock);
        takes.clear();
        regions.clear();
        clearHistory();
    }

    notifyChanged();
}

Take* CompEngine::getTake (int index) noexcept
{
    return juce::isPositiveAndBelow (index, (int) takes.size()) ? &takes[(size_t) index] : nullptr;
}

const Take* CompEngine::getTake (int index) const noexcept
{
    return juce::isPositiveAndBelow (index, (int) takes.size()) ? &takes[(size_t) index] : nullptr;
}

void CompEngine::setTakeColour (int index, juce::Colour c)
{
    if (auto* t = getTake (index))
    {
        t->colour = c;
        notifyChanged();
    }
}

void CompEngine::setTakeMuted (int index, bool muted)
{
    if (auto* t = getTake (index))
    {
        pushUndo();
        t->muted = muted;
        notifyChanged();
    }
}

void CompEngine::renameTake (int index, const juce::String& name)
{
    if (auto* t = getTake (index))
    {
        t->name = name;
        notifyChanged();
    }
}

void CompEngine::setTakeOffsetSamples (int index, int64_t offsetSamples)
{
    if (auto* t = getTake (index))
    {
        pushUndo();
        t->offsetSamples = offsetSamples;
        notifyChanged();
    }
}

void CompEngine::nudgeTakeOffsetMs (int index, double deltaMs)
{
    if (auto* t = getTake (index))
    {
        pushUndo();
        t->offsetSamples += (int64_t) std::llround (deltaMs * 0.001 * sampleRate);
        notifyChanged();
    }
}

void CompEngine::resetTakeOffset (int index)
{
    setTakeOffsetSamples (index, 0);
}

void CompEngine::resetAllOffsets()
{
    const bool any = std::any_of (takes.begin(), takes.end(),
                                  [] (const Take& t) { return t.offsetSamples != 0; });

    if (! any)
        return;

    pushUndo();

    for (auto& t : takes)
        t.offsetSamples = 0;

    notifyChanged();
}

int64_t CompEngine::findAlignmentLag (const Take& reference, const Take& other, double sr)
{
    const int refN = reference.audio.getNumSamples();
    const int othN = other.audio.getNumSamples();

    if (refN < 256 || othN < 256 || sr <= 0.0)
        return 0;

    // Analyse up to ~12s of audio, downsampled for speed
    const int maxAnalyse = (int) std::llround (12.0 * sr);
    const int hop = juce::jmax (1, (int) std::llround (sr / 800.0)); // ~800 Hz
    const int searchMax = (int) std::llround (2.5 * sr);             // ±2.5s

    const int refLen = juce::jmin (refN, maxAnalyse);
    const int othLen = juce::jmin (othN, maxAnalyse);

    std::vector<float> refDS, othDS;
    refDS.reserve ((size_t) (refLen / hop) + 1);
    othDS.reserve ((size_t) (othLen / hop) + 1);

    auto pushDownsampled = [hop] (const juce::AudioBuffer<float>& buf, int len, std::vector<float>& out)
    {
        for (int i = 0; i + hop <= len; i += hop)
        {
            float sum = 0.0f;
            for (int j = 0; j < hop; ++j)
                sum += buf.getSample (0, i + j);
            out.push_back (sum / (float) hop);
        }
    };

    pushDownsampled (reference.audio, refLen, refDS);
    pushDownsampled (other.audio, othLen, othDS);

    if (refDS.size() < 32 || othDS.size() < 32)
        return 0;

    const int searchBins = searchMax / hop;
    double bestScore = -1.0e100;
    int bestLagBins = 0;

    for (int lag = -searchBins; lag <= searchBins; ++lag)
    {
        double corr = 0.0;
        double eRef = 0.0;
        double eOth = 0.0;
        int count = 0;

        for (int i = 0; i < (int) refDS.size(); ++i)
        {
            const int j = i + lag;
            if (j < 0 || j >= (int) othDS.size())
                continue;

            const double a = (double) refDS[(size_t) i];
            const double b = (double) othDS[(size_t) j];
            corr += a * b;
            eRef += a * a;
            eOth += b * b;
            ++count;
        }

        if (count < 16)
            continue;

        const double denom = std::sqrt (eRef * eOth) + 1.0e-12;
        const double score = corr / denom;

        if (score > bestScore)
        {
            bestScore = score;
            bestLagBins = lag;
        }
    }

    // other[i+L] ~= ref[i]  =>  offsetOther = offsetRef - L
    return (int64_t) bestLagBins * (int64_t) hop;
}

int CompEngine::autoAlignTakes (int referenceIndex)
{
    if (! juce::isPositiveAndBelow (referenceIndex, (int) takes.size()))
        return 0;

    const auto before = makeSnapshot();
    const auto& reference = takes[(size_t) referenceIndex];
    int adjusted = 0;

    for (int i = 0; i < (int) takes.size(); ++i)
    {
        if (i == referenceIndex)
            continue;

        auto& other = takes[(size_t) i];
        const auto lag = findAlignmentLag (reference, other, sampleRate);
        const auto newOffset = reference.offsetSamples - lag;

        if (newOffset != other.offsetSamples)
        {
            other.offsetSamples = newOffset;
            ++adjusted;
        }
    }

    if (adjusted > 0)
    {
        undoStack.push_back (before);
        redoStack.clear();
        notifyChanged();
    }

    return adjusted;
}

bool CompEngine::applyTimestampAlignment()
{
    if (takes.empty() || ! regions.empty())
        return false;

    int64_t earliest = std::numeric_limits<int64_t>::max();

    for (const auto& t : takes)
    {
        if (t.timeReference < 0)
            return false;

        earliest = juce::jmin (earliest, t.timeReference);
    }

    for (auto& t : takes)
        t.offsetSamples = t.timeReference - earliest;

    songOffsetSamples.store (earliest);
    notifyChanged();
    return true;
}

void CompEngine::placeTakes (const std::vector<int64_t>& takeOffsets, int64_t songOffset)
{
    if (takeOffsets.size() != takes.size())
        return;

    {
        const juce::ScopedLock sl (renderLock);

        for (size_t i = 0; i < takes.size(); ++i)
            takes[i].offsetSamples = takeOffsets[i];
    }

    songOffsetSamples.store (songOffset);
    notifyChanged();
}

//==============================================================================
bool CompEngine::loadBacking (const juce::File& file, double targetSampleRate)
{
    juce::AudioBuffer<float> audio;
    double sourceRate = 0.0;
    int64_t timeRef = -1;

    if (! readAudioFile (file, targetSampleRate > 0.0 ? targetSampleRate : sampleRate, false,
                         audio, sourceRate, timeRef))
        return false;

    {
        const juce::ScopedLock sl (renderLock);
        backing.arrangement = {};
        backing.file = file;
        backing.audio = std::move (audio);
    }

    notifyChanged();
    return true;
}

void CompEngine::clearBacking()
{
    {
        const juce::ScopedLock sl (renderLock);
        backing.arrangement = {};
        backing.file = juce::File{};
        backing.audio.setSize (2, 0);
    }

    notifyChanged();
}

void CompEngine::setBackingGain (float gain) noexcept
{
    backing.gain = juce::jlimit (0.0f, 2.0f, gain);
}

void CompEngine::setBackingMuted (bool muted) noexcept
{
    backing.muted = muted;
    notifyChanged();
}

void CompEngine::setSongOffsetSamples (int64_t samples)
{
    songOffsetSamples.store (samples);
    notifyChanged();
}

void CompEngine::nudgeSongOffsetMs (double deltaMs)
{
    setSongOffsetSamples (songOffsetSamples.load() + (int64_t) std::llround (deltaMs * 0.001 * sampleRate));
}

//==============================================================================
void CompEngine::setTempo (double newBpm, int numerator)
{
    bpm = newBpm > 0.0 ? juce::jlimit (20.0, 400.0, newBpm) : 0.0;
    timeSigNumerator = juce::jlimit (1, 32, numerator);
    notifyChanged();
}

double CompEngine::getBeatLengthSamples() const noexcept
{
    return bpm > 0.0 ? sampleRate * 60.0 / bpm : 0.0;
}

int64_t CompEngine::snapToBeat (int64_t sample) const noexcept
{
    const double beat = getBeatLengthSamples();

    if (beat <= 0.0)
        return sample;

    const auto offset = songOffsetSamples.load();
    const double songPos = (double) (sample + offset);
    return (int64_t) std::llround (std::round (songPos / beat) * beat) - offset;
}

//==============================================================================
void CompEngine::swipeSelect (int takeIndex, int64_t startSample, int64_t endSample)
{
    if (! juce::isPositiveAndBelow (takeIndex, (int) takes.size()))
        return;

    if (endSample <= startSample)
        return;

    startSample = juce::jmax<int64_t> (0, startSample);
    endSample   = juce::jmax (startSample + 1, endSample);

    pushUndo();

    std::vector<CompRegion> next;
    next.reserve (regions.size() + 1);

    // Keep non-overlapping parts of existing regions
    for (const auto& r : regions)
    {
        if (r.endSample <= startSample || r.startSample >= endSample)
        {
            next.push_back (r);
            continue;
        }

        // Left remnant
        if (r.startSample < startSample)
            next.push_back ({ r.takeIndex, r.startSample, startSample });

        // Right remnant
        if (r.endSample > endSample)
            next.push_back ({ r.takeIndex, endSample, r.endSample });
    }

    next.push_back ({ takeIndex, startSample, endSample });
    selectedPart = next.back();

    {
        const juce::ScopedLock sl (renderLock);
        regions = std::move (next);
        sortAndMergeRegions();
    }

    notifyChanged();
}

void CompEngine::clearRegions()
{
    if (regions.empty())
        return;

    pushUndo();

    {
        const juce::ScopedLock sl (renderLock);
        regions.clear();
    }

    notifyChanged();
}

void CompEngine::removeRegion (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) regions.size()))
        return;

    pushUndo();

    {
        const juce::ScopedLock sl (renderLock);
        regions.erase (regions.begin() + index);
    }

    notifyChanged();
}

CompRegion CompEngine::getRegion (int index) const
{
    jassert (juce::isPositiveAndBelow (index, (int) regions.size()));
    return regions[(size_t) index];
}

int CompEngine::getRegionIndexAt (int64_t sample) const noexcept
{
    for (size_t i = 0; i < regions.size(); ++i)
        if (sample >= regions[i].startSample && sample < regions[i].endSample)
            return (int) i;

    return -1;
}

int CompEngine::getActiveTakeAt (int64_t sample) const noexcept
{
    const int i = getRegionIndexAt (sample);
    return i >= 0 ? regions[(size_t) i].takeIndex : -1;
}

bool CompEngine::assignTakeAt (int64_t sample, int takeIndex)
{
    const int ri = getRegionIndexAt (sample);

    if (ri < 0 || ! juce::isPositiveAndBelow (takeIndex, (int) takes.size())
        || regions[(size_t) ri].takeIndex == takeIndex)
        return false;

    pushUndo();

    {
        const juce::ScopedLock sl (renderLock);
        regions[(size_t) ri].takeIndex = takeIndex;
        selectedPart = regions[(size_t) ri];
        sortAndMergeRegions();
    }

    notifyChanged();
    return true;
}

bool CompEngine::stepTakeAt (int64_t sample, int direction)
{
    const int ri = getRegionIndexAt (sample);
    const int n = (int) takes.size();

    if (ri < 0 || n < 2)
        return false;

    const int next = ((regions[(size_t) ri].takeIndex + direction) % n + n) % n;
    return assignTakeAt (sample, next);
}

void CompEngine::selectRegion (int index)
{
    if (juce::isPositiveAndBelow (index, (int) regions.size()))
        selectedPart = regions[(size_t) index];
}

CompRegion CompEngine::getSelectedPart() const noexcept
{
    if (selectedPart.length() > 0)
    {
        const int ri = getRegionIndexAt (selectedPart.startSample);

        if (ri >= 0 && regions[(size_t) ri].endSample >= selectedPart.endSample)
            return { regions[(size_t) ri].takeIndex, selectedPart.startSample, selectedPart.endSample };
    }

    return {};
}

bool CompEngine::stepSelectedPart (int direction)
{
    const auto part = getSelectedPart();
    const int n = (int) takes.size();

    if (part.length() == 0 || n < 2)
        return false;

    swipeSelect (((part.takeIndex + direction) % n + n) % n, part.startSample, part.endSample);
    return true;
}

void CompEngine::beginEdgeDrag()
{
    pushUndo();
}

void CompEngine::moveRegionEdge (int regionIndex, bool startEdge, int64_t newSample)
{
    if (! juce::isPositiveAndBelow (regionIndex, (int) regions.size()))
        return;

    {
        const juce::ScopedLock sl (renderLock);
        auto& r = regions[(size_t) regionIndex];

        if (startEdge)
        {
            CompRegion* prev = regionIndex > 0 ? &regions[(size_t) regionIndex - 1] : nullptr;
            const bool abutting = prev != nullptr && prev->endSample == r.startSample;
            const int64_t lo = abutting ? prev->startSample + minRegionLength
                                        : (prev != nullptr ? prev->endSample : 0);
            newSample = juce::jlimit (lo, r.endSample - minRegionLength, newSample);

            if (abutting)
                prev->endSample = newSample;

            r.startSample = newSample;
        }
        else
        {
            CompRegion* next = regionIndex + 1 < (int) regions.size() ? &regions[(size_t) regionIndex + 1] : nullptr;
            const bool abutting = next != nullptr && next->startSample == r.endSample;
            const int64_t hi = abutting ? next->endSample - minRegionLength
                                        : (next != nullptr ? next->startSample
                                                           : std::numeric_limits<int64_t>::max() / 2);
            newSample = juce::jlimit (r.startSample + minRegionLength, hi, newSample);

            if (abutting)
                next->startSample = newSample;

            r.endSample = newSample;
        }

        selectedPart = r;
    }

    notifyChanged();
}

void CompEngine::sortAndMergeRegions()
{
    std::sort (regions.begin(), regions.end(),
               [] (const CompRegion& a, const CompRegion& b)
               {
                   return a.startSample < b.startSample;
               });

    if (regions.empty())
        return;

    std::vector<CompRegion> merged;
    merged.reserve (regions.size());
    merged.push_back (regions.front());

    for (size_t i = 1; i < regions.size(); ++i)
    {
        auto& last = merged.back();
        const auto& cur = regions[i];

        if (cur.takeIndex == last.takeIndex && cur.startSample <= last.endSample)
            last.endSample = juce::jmax (last.endSample, cur.endSample);
        else
            merged.push_back (cur);
    }

    regions = std::move (merged);
}

//==============================================================================
CompEngine::Snapshot CompEngine::makeSnapshot() const
{
    Snapshot s;
    s.regions = regions;

    for (const auto& t : takes)
    {
        s.offsets.push_back (t.offsetSamples);
        s.muted.push_back (t.muted);
    }

    return s;
}

void CompEngine::restoreSnapshot (const Snapshot& s)
{
    const juce::ScopedLock sl (renderLock);
    regions = s.regions;

    if (s.offsets.size() == takes.size())
    {
        for (size_t i = 0; i < takes.size(); ++i)
        {
            takes[i].offsetSamples = s.offsets[i];
            takes[i].muted = s.muted[i];
        }
    }
}

void CompEngine::pushUndo()
{
    undoStack.push_back (makeSnapshot());

    if (undoStack.size() > maxUndoSteps)
        undoStack.erase (undoStack.begin());

    redoStack.clear();
}

void CompEngine::clearHistory()
{
    undoStack.clear();
    redoStack.clear();
}

void CompEngine::undo()
{
    if (undoStack.empty())
        return;

    redoStack.push_back (makeSnapshot());
    restoreSnapshot (undoStack.back());
    undoStack.pop_back();
    notifyChanged();
}

void CompEngine::redo()
{
    if (redoStack.empty())
        return;

    undoStack.push_back (makeSnapshot());
    restoreSnapshot (redoStack.back());
    redoStack.pop_back();
    notifyChanged();
}

//==============================================================================
void CompEngine::setCrossfadeSamples (int samples) noexcept
{
    crossfadeSamples.store (juce::jlimit (0, 4096, samples));
}

int64_t CompEngine::getLengthSamples() const noexcept
{
    int64_t maxLen = 0;

    for (const auto& t : takes)
        maxLen = juce::jmax (maxLen, (int64_t) t.audio.getNumSamples() + t.offsetSamples);

    for (const auto& r : regions)
        maxLen = juce::jmax (maxLen, r.endSample);

    return juce::jmax<int64_t> (0, maxLen);
}

float CompEngine::readTakeSample (const Take& take, int64_t timelineSample) const noexcept
{
    const int64_t sample = timelineSample - take.offsetSamples;

    if (take.muted || sample < 0 || sample >= take.audio.getNumSamples())
        return 0.0f;

    return take.audio.getSample (0, (int) sample);
}

void CompEngine::render (juce::AudioBuffer<float>& out, int64_t timelinePos, int numSamples, int outStart) const
{
    const juce::ScopedTryLock tl (renderLock);
    const int outChans = out.getNumChannels();

    for (int ch = 0; ch < outChans; ++ch)
        out.clear (ch, outStart, numSamples);

    if (! tl.isLocked() || takes.empty() || numSamples <= 0)
        return;

    const int xf = crossfadeSamples.load();

    for (int i = 0; i < numSamples; ++i)
    {
        const int64_t pos = timelinePos + i;
        float sample = 0.0f;

        for (const auto& r : regions)
        {
            if (pos < r.startSample || pos >= r.endSample)
                continue;

            const auto* take = getTake (r.takeIndex);
            if (take == nullptr)
                break;

            float gain = 1.0f;
            const int64_t intoRegion = pos - r.startSample;
            const int64_t fromEnd = r.endSample - pos;

            // Equal-power fades at region edges
            if (xf > 0 && intoRegion < xf)
                gain *= std::sin ((float) intoRegion / (float) xf * juce::MathConstants<float>::halfPi);

            if (xf > 0 && fromEnd <= xf)
                gain *= std::sin ((float) fromEnd / (float) xf * juce::MathConstants<float>::halfPi);

            sample = readTakeSample (*take, pos) * gain;
            break;
        }

        for (int ch = 0; ch < outChans; ++ch)
            out.setSample (ch, outStart + i, sample);
    }
}

void CompEngine::renderTake (juce::AudioBuffer<float>& out, int takeIndex, int64_t timelinePos,
                             int numSamples, int outStart) const
{
    const juce::ScopedTryLock tl (renderLock);
    const int outChans = out.getNumChannels();

    for (int ch = 0; ch < outChans; ++ch)
        out.clear (ch, outStart, numSamples);

    const auto* take = tl.isLocked() ? getTake (takeIndex) : nullptr;

    if (take == nullptr)
        return;

    for (int i = 0; i < numSamples; ++i)
    {
        const int64_t s = timelinePos + i - take->offsetSamples;

        if (s < 0 || s >= take->audio.getNumSamples())
            continue;

        const float v = take->audio.getSample (0, (int) s);

        for (int ch = 0; ch < outChans; ++ch)
            out.setSample (ch, outStart + i, v);
    }
}

void CompEngine::addBacking (juce::AudioBuffer<float>& out, int64_t timelinePos, int numSamples, int outStart) const
{
    const juce::ScopedTryLock tl (renderLock);

    if (! tl.isLocked() || ! backing.isLoaded() || backing.muted)
        return;

    const int64_t len = backing.audio.getNumSamples();
    const int64_t first = timelinePos + songOffsetSamples.load();
    const int outChans = out.getNumChannels();

    // Clip the requested window to the part that overlaps the backing audio
    const int64_t startIdx = juce::jmax<int64_t> (0, first);
    const int64_t endIdx = juce::jmin (len, first + numSamples);

    if (endIdx <= startIdx)
        return;

    const int dest = outStart + (int) (startIdx - first);
    const int count = (int) (endIdx - startIdx);

    if (outChans == 1)
    {
        out.addFrom (0, dest, backing.audio, 0, (int) startIdx, count, backing.gain * 0.5f);
        out.addFrom (0, dest, backing.audio, 1, (int) startIdx, count, backing.gain * 0.5f);
        return;
    }

    for (int ch = 0; ch < outChans; ++ch)
        out.addFrom (ch, dest, backing.audio, juce::jmin (ch, 1), (int) startIdx, count, backing.gain);
}

bool CompEngine::exportComp (const juce::File& destFile, int64_t timelineStart) const
{
    const auto endSample = getLengthSamples();
    const auto length = endSample - timelineStart;

    if (length <= 0)
        return false;

    destFile.getParentDirectory().createDirectory();
    destFile.deleteFile();

    juce::WavAudioFormat wav;
    auto stream = std::make_unique<juce::FileOutputStream> (destFile);

    if (stream->failedToOpen())
        return false;

    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (stream.get(), sampleRate, 2u, 24, {}, 0));

    if (writer == nullptr)
        return false;

    stream.release(); // writer owns the stream

    // Block the audio thread's try-lock rather than risk rendering silence
    const juce::ScopedLock sl (renderLock);
    constexpr int chunk = 65536;
    juce::AudioBuffer<float> buffer (2, chunk);

    for (int64_t pos = 0; pos < length; pos += chunk)
    {
        const int n = (int) juce::jmin<int64_t> (chunk, length - pos);
        render (buffer, timelineStart + pos, n);

        if (! writer->writeFromAudioSampleBuffer (buffer, 0, n))
            return false;
    }

    return true;
}

//==============================================================================
juce::ValueTree CompEngine::toValueTree() const
{
    juce::ValueTree tree ("COMP");
    tree.setProperty ("sampleRate", sampleRate, nullptr);
    tree.setProperty ("crossfade", crossfadeSamples.load(), nullptr);
    tree.setProperty ("songOffset", (juce::int64) songOffsetSamples.load(), nullptr);
    tree.setProperty ("bpm", bpm, nullptr);
    tree.setProperty ("tsNum", timeSigNumerator, nullptr);

    for (const auto& take : takes)
    {
        juce::ValueTree t ("TAKE");
        t.setProperty ("name", take.name, nullptr);
        t.setProperty ("file", take.file.getFullPathName(), nullptr);
        t.setProperty ("colour", take.colour.toString(), nullptr);
        t.setProperty ("muted", take.muted, nullptr);
        t.setProperty ("offset", (juce::int64) take.offsetSamples, nullptr);
        if (take.arrangement.isValid()) t.appendChild (take.arrangement.createCopy(), nullptr);
        tree.appendChild (t, nullptr);
    }

    for (const auto& r : regions)
    {
        juce::ValueTree reg ("REGION");
        reg.setProperty ("take", r.takeIndex, nullptr);
        reg.setProperty ("start", (juce::int64) r.startSample, nullptr);
        reg.setProperty ("end", (juce::int64) r.endSample, nullptr);
        tree.appendChild (reg, nullptr);
    }

    if (backing.file != juce::File{})
    {
        juce::ValueTree b ("BACKING");
        b.setProperty ("file", backing.file.getFullPathName(), nullptr);
        b.setProperty ("gain", backing.gain, nullptr);
        b.setProperty ("muted", backing.muted, nullptr);
        if (backing.arrangement.isValid()) b.appendChild (backing.arrangement.createCopy(), nullptr);
        tree.appendChild (b, nullptr);
    }

    return tree;
}

void CompEngine::fromValueTree (const juce::ValueTree& tree, double targetSampleRate)
{
    {
        const juce::ScopedLock sl (renderLock);
        takes.clear();
        regions.clear();
        backing.arrangement = {};
        backing.file = juce::File{};
        backing.audio.setSize (2, 0);
        clearHistory();
    }

    if (! tree.hasType ("COMP"))
    {
        notifyChanged();
        return;
    }

    const double storedRate = (double) tree.getProperty ("sampleRate", targetSampleRate);
    const double workRate = targetSampleRate > 0.0 ? targetSampleRate : storedRate;
    const double scale = storedRate > 0.0 ? workRate / storedRate : 1.0;
    auto rescale = [scale] (const juce::var& v) { return (int64_t) std::llround ((double) (juce::int64) v * scale); };

    sampleRate = workRate;
    crossfadeSamples.store ((int) rescale (tree.getProperty ("crossfade", defaultCrossfadeSamples)));
    songOffsetSamples.store (rescale (tree.getProperty ("songOffset", (juce::int64) 0)));
    bpm = (double) tree.getProperty ("bpm", 0.0);
    timeSigNumerator = (int) tree.getProperty ("tsNum", 4);

    // Map saved take indices to loaded ones (missing files are skipped)
    std::vector<int> indexMap;

    for (const auto& child : tree)
    {
        if (! child.hasType ("TAKE"))
            continue;

        const juce::File file (child.getProperty ("file").toString());
        const int before = (int) takes.size();

        const auto lane = child.getChildWithName ("LANE");
        if (lane.isValid())
        {
            Take t;
            t.file = file;
            t.arrangement = lane;
            t.sourceSampleRate = workRate;
            if (assembleLane (lane, workRate, true, t.audio))
            {
                const juce::ScopedLock sl (renderLock);
                takes.push_back (std::move (t));
            }
        }
        else if (file.existsAsFile())
            importTake (file, workRate);

        if ((int) takes.size() > before)
        {
            if (auto* t = getTake (before))
            {
                t->name = child.getProperty ("name", t->name).toString();
                t->colour = juce::Colour::fromString (child.getProperty ("colour").toString());
                t->muted = (bool) child.getProperty ("muted", false);
                t->offsetSamples = rescale (child.getProperty ("offset", (juce::int64) 0));
            }

            indexMap.push_back (before);
        }
        else
        {
            indexMap.push_back (-1);
        }
    }

    {
        const juce::ScopedLock sl (renderLock);

        for (const auto& child : tree)
        {
            if (! child.hasType ("REGION"))
                continue;

            const int saved = (int) child.getProperty ("take", 0);

            CompRegion r;
            r.takeIndex = juce::isPositiveAndBelow (saved, (int) indexMap.size()) ? indexMap[(size_t) saved] : -1;
            r.startSample = rescale (child.getProperty ("start", (juce::int64) 0));
            r.endSample = rescale (child.getProperty ("end", (juce::int64) 0));

            if (r.takeIndex >= 0 && r.endSample > r.startSample)
                regions.push_back (r);
        }

        sortAndMergeRegions();
    }

    const auto b = tree.getChildWithName ("BACKING");

    if (b.isValid())
    {
        const juce::File file (b.getProperty ("file").toString());

        const auto lane = b.getChildWithName ("LANE");
        if (lane.isValid())
        {
            juce::AudioBuffer<float> audio;
            if (assembleLane (lane, workRate, false, audio))
            {
                const juce::ScopedLock sl (renderLock);
                backing.file = file;
                backing.arrangement = lane;
                backing.audio = std::move (audio);
            }
        }
        else if (file.existsAsFile())
            loadBacking (file, workRate);

        backing.gain = (float) b.getProperty ("gain", 0.8f);
        backing.muted = (bool) b.getProperty ("muted", false);
    }

    notifyChanged();
}

void CompEngine::notifyChanged()
{
    auto len = getLengthSamples();

    if (backing.isLoaded())
        len = juce::jmax (len, (int64_t) backing.audio.getNumSamples() - songOffsetSamples.load());

    hasRegions.store (! regions.empty());
    cachedPlaybackLength.store (len);
    listeners.call ([] (Listener& l) { l.compChanged(); });
}
