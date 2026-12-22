#pragma once

#include <juce_core/juce_core.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

//==============================================================================
/**
    Reads where clips sit on the timeline from a saved Mixcraft project (.mx9).

    Mixcraft's external editor only hands over audio files, so this is the only
    way to line takes and the backing up the way they are in the song.
*/
namespace MixcraftProject
{
    struct Clip
    {
        juce::File file;
        double bpm = 0;
        int track = 0;
        juce::String trackName;
        double startMs = 0.0;    // clip start on the song timeline
        double offsetMs = 0.0;   // how far into the file the clip starts
        double lengthMs = 0.0;
        int lane = 0;            // take lane within its track, 0 = top

        /** Top lane first, then earliest on the timeline. */
        bool isAbove (const Clip& other) const noexcept
        {
            return lane != other.lane ? lane < other.lane : startMs < other.startMs;
        }

        /** Song time of the file's first sample. */
        double fileStartMs() const noexcept { return startMs - offsetMs; }
    };

    namespace detail
    {
        // ClpA chunk layout (Mixcraft 9): two MAX_PATH paths, then the clip times as doubles
        constexpr size_t pathOffset = 8;
        constexpr size_t pathLength = 260;
        constexpr size_t startOffset = 536;
        constexpr size_t lengthOffset = 544;
        constexpr size_t fileOffsetOffset = 552;
        constexpr size_t laneOffset = 960;
        constexpr size_t minClipSize = 964;

        inline double readDouble (const char* p) noexcept
        {
            double v;
            std::memcpy (&v, p, sizeof (v));
            return v;
        }

        inline uint32_t readSize (const char* p) noexcept
        {
            return juce::ByteOrder::littleEndianInt (p);
        }

        inline bool isSaneTime (double ms) noexcept
        {
            return std::isfinite (ms) && ms >= 0.0 && ms < 1.0e9;
        }

        inline void readChunks (const char* data, size_t begin, size_t end, std::vector<Clip>& clips, int& track, juce::String& name, double& tempo, int depth = 0)
        {
            if (depth > 32) return;
            for (size_t pos = begin; pos + 8 <= end;)
            {
                const auto* id = data + pos;
                const size_t size = readSize (data + pos + 4);
                const size_t body = pos + 8;

                if (size > end - body)
                    return;

                if (std::memcmp (id, "LIST", 4) == 0 && size >= 4)
                {
                    readChunks (data, body + 4, body + size, clips, track, name, tempo, depth + 1);
                }
                else if (std::memcmp (id, "Mark", 4) == 0 && size >= 384 && tempo == 0)
                {
                    const double bpm = readDouble (data + body + 376);
                    if (bpm >= 10 && bpm <= 999) tempo = bpm;
                }
                else if (std::memcmp (id, "TrkA", 4) == 0 && size > pathOffset)
                {
                    ++track;
                    const auto* text = data + body + pathOffset;
                    name = juce::String::fromUTF8 (text, (int) strnlen (text, std::min (pathLength, size - pathOffset)));
                    if (name.isEmpty()) name = "Audio " + juce::String (track);
                }
                else if (std::memcmp (id, "ClpA", 4) == 0 && size >= minClipSize)
                {
                    const auto* clip = data + body;
                    const auto* path = clip + pathOffset;
                    const auto pathLen = (int) strnlen (path, pathLength);

                    Clip c;
                    c.track = track;
                    c.trackName = name;
                    c.startMs = readDouble (clip + startOffset);
                    c.lengthMs = readDouble (clip + lengthOffset);
                    c.offsetMs = readDouble (clip + fileOffsetOffset);
                    c.lane = juce::jlimit (0, 999, (int) juce::ByteOrder::littleEndianInt (clip + laneOffset));

                    const auto pathString = juce::String::fromUTF8 (path, pathLen);

                    if (pathLen > 0 && juce::File::isAbsolutePath (pathString)
                        && isSaneTime (c.startMs) && isSaneTime (c.lengthMs) && isSaneTime (c.offsetMs))
                    {
                        c.file = juce::File (pathString);
                        clips.push_back (c);
                    }
                }

                pos = body + size + (size & 1);
            }
        }

        /** Name without extension or the " 2" Mixcraft adds to an edited copy. */
        inline juce::String baseName (const juce::File& f)
        {
            auto name = f.getFileNameWithoutExtension();
            const auto space = name.lastIndexOfChar (' ');
            const auto suffix = name.substring (space + 1);

            if (space > 0 && suffix.isNotEmpty() && suffix.containsOnly ("0123456789"))
                name = name.substring (0, space);

            return name;
        }
    }

    /** Every audio clip in the project, in file order. Empty if it is not a Mixcraft project. */
    inline std::vector<Clip> readClips (const juce::File& projectFile)
    {
        juce::MemoryBlock block;

        if (! projectFile.loadFileAsData (block) || block.getSize() < 12)
            return {};

        const auto* data = static_cast<const char*> (block.getData());

        if (std::memcmp (data, "RIFF", 4) != 0 || std::memcmp (data + 8, "MXC", 3) != 0)
            return {};

        std::vector<Clip> clips;
        int track = 0;
        juce::String name;
        double tempo = 0;
        detail::readChunks (data, 12, block.getSize(), clips, track, name, tempo);
        // MX9 constant-tempo projects store starts in 120 BPM timeline units.
        // Durations and trims refer to source audio and are already milliseconds.
        if (tempo > 0)
            for (auto& clip : clips)
            {
                clip.bpm = tempo;
                clip.startMs *= 120.0 / tempo;
            }
        for (auto& clip : clips)
            if (! clip.file.existsAsFile())
            {
                const auto local = projectFile.getSiblingFile (clip.file.getFileName());
                if (local.existsAsFile()) clip.file = local;
            }
        return clips;
    }

    /**
        The clip that plays `file`: same path first, then same name, then the
        original of a copy made by "Edit A Copy Of The Sound".
    */
    inline const Clip* findClip (const std::vector<Clip>& clips, const juce::File& file)
    {
        for (const auto& c : clips)
            if (c.file == file)
                return &c;

        for (const auto& c : clips)
            if (c.file.getFileName().equalsIgnoreCase (file.getFileName()))
                return &c;

        const auto base = detail::baseName (file);

        for (const auto& c : clips)
            if (detail::baseName (c.file).equalsIgnoreCase (base))
                return &c;

        return nullptr;
    }

    /** Projects in the file's folder, newest first (Mixcraft records into the project folder). */
    inline juce::Array<juce::File> projectsNextTo (const juce::File& file)
    {
        auto projects = file.getParentDirectory().findChildFiles (juce::File::findFiles, false, "*.mx9");

        std::sort (projects.begin(), projects.end(), [] (const juce::File& a, const juce::File& b)
        {
            return a.getLastModificationTime() > b.getLastModificationTime();
        });

        return projects;
    }
}
