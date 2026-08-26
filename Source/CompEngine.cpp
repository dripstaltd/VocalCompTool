#include "CompEngine.h"
#include <algorithm>
#include <cmath>

//==============================================================================
CompEngine::CompEngine()
{
    formatManager.registerBasicFormats();
}

juce::Colour CompEngine::laneColour (int index) noexcept
{
    static const juce::Colour colours[numLaneColours] = {
        juce::Colour (0xff4fc3f7), // sky
        juce::Colour (0xffff8a65), // coral
        juce::Colour (0xff81c784), // green
        juce::Colour (0xffffd54f), // amber
        juce::Colour (0xffce93d8), // lilac
        juce::Colour (0xff4db6ac), // teal
        juce::Colour (0xffef9a9a), // rose
        juce::Colour (0xff90caf9)  // blue
    };

    return colours[juce::jlimit (0, numLaneColours - 1, index % numLaneColours)];
}

//==============================================================================
bool CompEngine::importTake (const juce::File& file, double targetSampleRate)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));

    if (reader == nullptr)
        return false;

    Take take;
    take.name = file.getFileNameWithoutExtension();
    take.file = file;
    take.colour = laneColour ((int) takes.size());
    take.sourceSampleRate = reader->sampleRate;

    const auto numSourceSamples = (int) reader->lengthInSamples;
    const int numChannels = (int) reader->numChannels;

    juce::AudioBuffer<float> source ((int) juce::jmax (1, numChannels), numSourceSamples);
    reader->read (&source, 0, numSourceSamples, 0, true, true);

    // Mix down to mono for comping, then resample to host rate if needed
    juce::AudioBuffer<float> mono (1, numSourceSamples);
    mono.clear();

    for (int ch = 0; ch < source.getNumChannels(); ++ch)
        mono.addFrom (0, 0, source, ch, 0, numSourceSamples,
                      1.0f / (float) source.getNumChannels());

    if (targetSampleRate > 0.0 && std::abs (targetSampleRate - take.sourceSampleRate) > 1.0)
    {
        const double ratio = take.sourceSampleRate / targetSampleRate;
        const int destLen = juce::jmax (1, (int) std::llround ((double) numSourceSamples / ratio));

        take.audio.setSize (1, destLen);
        take.audio.clear();

        juce::LagrangeInterpolator interpolator;
        interpolator.process (ratio,
                              mono.getReadPointer (0),
                              take.audio.getWritePointer (0),
                              destLen);
    }
    else
    {
        take.audio = std::move (mono);
    }

    sampleRate = targetSampleRate > 0.0 ? targetSampleRate : take.sourceSampleRate;
    takes.push_back (std::move (take));
    notifyChanged();
    return true;
}

void CompEngine::removeTake (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) takes.size()))
        return;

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
    notifyChanged();
}

void CompEngine::clearTakes()
{
    takes.clear();
    regions.clear();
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
        t->offsetSamples = offsetSamples;
        notifyChanged();
    }
}

void CompEngine::nudgeTakeOffsetMs (int index, double deltaMs)
{
    if (auto* t = getTake (index))
    {
        const auto delta = (int64_t) std::llround (deltaMs * 0.001 * sampleRate);
        t->offsetSamples += delta;
        notifyChanged();
    }
}

void CompEngine::resetTakeOffset (int index)
{
    setTakeOffsetSamples (index, 0);
}

void CompEngine::resetAllOffsets()
{
    bool any = false;

    for (auto& t : takes)
    {
        if (t.offsetSamples != 0)
        {
            t.offsetSamples = 0;
            any = true;
        }
    }

    if (any)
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
        notifyChanged();

    return adjusted;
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
    regions = std::move (next);
    sortAndMergeRegions();
    notifyChanged();
}

void CompEngine::clearRegions()
{
    regions.clear();
    notifyChanged();
}

void CompEngine::removeRegion (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) regions.size()))
        return;

    regions.erase (regions.begin() + index);
    notifyChanged();
}

CompRegion CompEngine::getRegion (int index) const
{
    jassert (juce::isPositiveAndBelow (index, (int) regions.size()));
    return regions[(size_t) index];
}

int CompEngine::getActiveTakeAt (int64_t sample) const noexcept
{
    for (const auto& r : regions)
        if (sample >= r.startSample && sample < r.endSample)
            return r.takeIndex;

    return -1;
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
void CompEngine::setCrossfadeSamples (int samples) noexcept
{
    crossfadeSamples.store (juce::jlimit (0, 4096, samples));
}

int64_t CompEngine::getLengthSamples() const noexcept
{
    int64_t maxLen = 0;

    for (const auto& t : takes)
    {
        const int64_t end = (int64_t) t.audio.getNumSamples() + t.offsetSamples;
        maxLen = juce::jmax (maxLen, end);
    }

    for (const auto& r : regions)
        maxLen = juce::jmax (maxLen, r.endSample);

    return juce::jmax<int64_t> (0, maxLen);
}

float CompEngine::readTakeSample (const Take& take, int64_t timelineSample, int /*channel*/) const noexcept
{
    const int64_t sample = timelineSample - take.offsetSamples;

    if (take.muted || sample < 0 || sample >= take.audio.getNumSamples())
        return 0.0f;

    return take.audio.getSample (0, (int) sample);
}

void CompEngine::render (juce::AudioBuffer<float>& out, int64_t timelinePos, int numSamples) const
{
    out.clear();

    if (takes.empty() || numSamples <= 0)
        return;

    const int outChans = out.getNumChannels();
    const int xf = crossfadeSamples.load();

    for (int i = 0; i < numSamples; ++i)
    {
        const int64_t pos = timelinePos + i;
        float sample = 0.0f;

        for (size_t ri = 0; ri < regions.size(); ++ri)
        {
            const auto& r = regions[ri];

            if (pos < r.startSample || pos >= r.endSample)
                continue;

            const auto* take = getTake (r.takeIndex);
            if (take == nullptr)
                break;

            float gain = 1.0f;
            const int64_t intoRegion = pos - r.startSample;
            const int64_t fromEnd = r.endSample - pos;

            // Fade in at region start (except first sample of entire comp if no prior)
            if (xf > 0 && intoRegion < xf)
            {
                const float t = (float) intoRegion / (float) xf;
                gain *= std::sin (t * juce::MathConstants<float>::halfPi); // equal-power
            }

            // Fade out at region end
            if (xf > 0 && fromEnd <= xf)
            {
                const float t = (float) fromEnd / (float) xf;
                gain *= std::sin (t * juce::MathConstants<float>::halfPi);
            }

            sample = readTakeSample (*take, pos, 0) * gain;
            break;
        }

        for (int ch = 0; ch < outChans; ++ch)
            out.setSample (ch, i, sample);
    }
}

bool CompEngine::exportComp (const juce::File& destFile) const
{
    const auto length = getLengthSamples();

    if (length <= 0)
        return false;

    juce::AudioBuffer<float> buffer (2, (int) length);
    render (buffer, 0, (int) length);

    destFile.deleteFile();

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::FileOutputStream> stream (new juce::FileOutputStream (destFile));

    if (stream->failedToOpen())
        return false;

    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (stream.get(), sampleRate, (unsigned int) 2, 24, {}, 0));

    if (writer == nullptr)
        return false;

    stream.release(); // writer owns the stream
    return writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
}

//==============================================================================
juce::ValueTree CompEngine::toValueTree() const
{
    juce::ValueTree tree ("COMP");
    tree.setProperty ("sampleRate", sampleRate, nullptr);
    tree.setProperty ("crossfade", crossfadeSamples.load(), nullptr);

    for (const auto& take : takes)
    {
        juce::ValueTree t ("TAKE");
        t.setProperty ("name", take.name, nullptr);
        t.setProperty ("file", take.file.getFullPathName(), nullptr);
        t.setProperty ("colour", take.colour.toString(), nullptr);
        t.setProperty ("muted", take.muted, nullptr);
        t.setProperty ("offset", (juce::int64) take.offsetSamples, nullptr);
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

    return tree;
}

void CompEngine::fromValueTree (const juce::ValueTree& tree, double targetSampleRate)
{
    takes.clear();
    regions.clear();

    if (! tree.hasType ("COMP"))
        return;

    sampleRate = (double) tree.getProperty ("sampleRate", targetSampleRate);
    crossfadeSamples.store ((int) tree.getProperty ("crossfade", defaultCrossfadeSamples));

    for (const auto& child : tree)
    {
        if (child.hasType ("TAKE"))
        {
            const juce::File file (child.getProperty ("file").toString());

            if (file.existsAsFile())
            {
                const int before = (int) takes.size();

                if (importTake (file, targetSampleRate > 0.0 ? targetSampleRate : sampleRate))
                {
                    // importTake already notified; suppress churn by patching after
                    if (auto* t = getTake (before))
                    {
                        t->name = child.getProperty ("name", t->name).toString();
                        t->colour = juce::Colour::fromString (child.getProperty ("colour").toString());
                        t->muted = (bool) child.getProperty ("muted", false);
                        t->offsetSamples = (juce::int64) child.getProperty ("offset", (juce::int64) 0);
                    }
                }
            }
        }
    }

    // Re-clear regions that importTake may have left empty, then load
    regions.clear();

    for (const auto& child : tree)
    {
        if (child.hasType ("REGION"))
        {
            CompRegion r;
            r.takeIndex = (int) child.getProperty ("take", 0);
            r.startSample = (juce::int64) child.getProperty ("start", (juce::int64) 0);
            r.endSample = (juce::int64) child.getProperty ("end", (juce::int64) 0);

            if (juce::isPositiveAndBelow (r.takeIndex, (int) takes.size()) && r.endSample > r.startSample)
                regions.push_back (r);
        }
    }

    sortAndMergeRegions();
    notifyChanged();
}

void CompEngine::notifyChanged()
{
    listeners.call ([] (Listener& l) { l.compChanged(); });
}
