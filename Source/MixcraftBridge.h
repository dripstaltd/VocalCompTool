#pragma once

#include <juce_core/juce_core.h>

//==============================================================================
/** Helpers for Mixcraft "Edit in external editor" launches. */
namespace MixcraftBridge
{
    inline bool isAudioFile (const juce::File& file)
    {
        const auto ext = file.getFileExtension().toLowerCase();
        return ext == ".wav" || ext == ".aif" || ext == ".aiff"
            || ext == ".flac" || ext == ".mp3" || ext == ".ogg";
    }

    /** Extract existing audio file paths from a process command line. */
    inline juce::Array<juce::File> audioFilesFromCommandLine (const juce::String& commandLine)
    {
        juce::Array<juce::File> files;
        const auto tokens = juce::StringArray::fromTokens (commandLine, true);

        for (const auto& token : tokens)
        {
            // Skip the executable path token
            if (token.containsIgnoreCase ("Vocal Comp") && token.endsWithIgnoreCase (".exe"))
                continue;

            juce::File f (token.unquoted());

            if (f.existsAsFile() && isAudioFile (f))
                files.add (f);
        }

        return files;
    }
}
