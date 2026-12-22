#pragma once

#include <juce_core/juce_core.h>
#include "CompSession.h"

//==============================================================================
/** Helpers for Mixcraft "Edit in external editor" and Vocal Comp Link launches. */
namespace MixcraftBridge
{
    inline bool isAudioFile (const juce::File& file)
    {
        const auto ext = file.getFileExtension().toLowerCase();
        return ext == ".wav" || ext == ".aif" || ext == ".aiff"
            || ext == ".flac" || ext == ".mp3" || ext == ".ogg";
    }

    /** Existing files named on a process command line (quoted paths allowed). */
    inline juce::Array<juce::File> filesFromCommandLine (const juce::String& commandLine)
    {
        juce::Array<juce::File> files;
        const auto tokens = juce::StringArray::fromTokens (commandLine, true);

        for (const auto& token : tokens)
        {
            const auto path = token.unquoted();

            if (! juce::File::isAbsolutePath (path))
                continue;

            juce::File f (path);

            // Skip the executable path token
            if (f.existsAsFile() && ! f.hasFileExtension (".exe"))
                files.add (f);
        }

        return files;
    }

    /** Extract existing audio file paths from a process command line. */
    inline juce::Array<juce::File> audioFilesFromCommandLine (const juce::String& commandLine)
    {
        juce::Array<juce::File> files;

        for (const auto& f : filesFromCommandLine (commandLine))
            if (isAudioFile (f))
                files.add (f);

        return files;
    }

    /** A Link session passed as  --session "C:\...\name.vcsession"  (or just the path). */
    inline juce::File sessionFromCommandLine (const juce::String& commandLine)
    {
        for (const auto& f : filesFromCommandLine (commandLine))
            if (f.hasFileExtension (CompSession::fileExtension))
                return f;

        return {};
    }
}
