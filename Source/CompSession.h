#pragma once

#include <juce_core/juce_core.h>

//==============================================================================
/**
    Hand-off file shared by the "Vocal Comp Link" VST3 (inside the DAW) and the
    Vocal Comp standalone editor.

    Link writes the session (takes, backing, song position, tempo) and launches
    Vocal Comp with it. Vocal Comp writes the finished comp to `returnFile`
    (padded so sample 0 == song start) and bumps `compVersion`; Link watches
    for that and plays / offers the file back to the DAW.
*/
struct CompSession
{
    static constexpr const char* fileExtension = ".vcsession";

    juce::String name;
    juce::Array<juce::File> takes;
    juce::File backing;
    juce::File returnFile;

    /** Song time (seconds) at which the takes' timeline position 0 sits. */
    double songOffsetSec = 0.0;
    double bpm = 0.0;
    int timeSigNumerator = 4;
    int timeSigDenominator = 4;

    int compVersion = 0;
    juce::String compWrittenAt;

    /** Vocal Comp's own edit state (regions, offsets ...), opaque to Link. */
    juce::ValueTree compState;

    //==========================================================================
    bool save (const juce::File& file) const
    {
        juce::XmlElement xml ("VOCALCOMP_SESSION");
        xml.setAttribute ("version", 1);
        xml.setAttribute ("name", name);
        xml.setAttribute ("returnFile", returnFile.getFullPathName());
        xml.setAttribute ("songOffsetSec", songOffsetSec);
        xml.setAttribute ("bpm", bpm);
        xml.setAttribute ("tsNum", timeSigNumerator);
        xml.setAttribute ("tsDen", timeSigDenominator);
        xml.setAttribute ("compVersion", compVersion);
        xml.setAttribute ("compWrittenAt", compWrittenAt);

        for (const auto& t : takes)
            xml.createNewChildElement ("TAKE")->setAttribute ("path", t.getFullPathName());

        if (backing != juce::File{})
            xml.createNewChildElement ("BACKING")->setAttribute ("path", backing.getFullPathName());

        if (compState.isValid())
            if (auto state = compState.createXml())
                xml.addChildElement (state.release());

        file.getParentDirectory().createDirectory();

        // Write-then-rename so the other process never reads a half-written file
        const auto temp = file.getSiblingFile (file.getFileName() + ".tmp");
        return xml.writeTo (temp) && temp.moveFileTo (file);
    }

    static std::optional<CompSession> load (const juce::File& file)
    {
        auto xml = juce::XmlDocument::parse (file);

        if (xml == nullptr || ! xml->hasTagName ("VOCALCOMP_SESSION"))
            return std::nullopt;

        CompSession s;
        s.name               = xml->getStringAttribute ("name", file.getFileNameWithoutExtension());
        s.returnFile         = juce::File (xml->getStringAttribute ("returnFile"));
        s.songOffsetSec      = xml->getDoubleAttribute ("songOffsetSec", 0.0);
        s.bpm                = xml->getDoubleAttribute ("bpm", 0.0);
        s.timeSigNumerator   = xml->getIntAttribute ("tsNum", 4);
        s.timeSigDenominator = xml->getIntAttribute ("tsDen", 4);
        s.compVersion        = xml->getIntAttribute ("compVersion", 0);
        s.compWrittenAt      = xml->getStringAttribute ("compWrittenAt");

        for (auto* child : xml->getChildIterator())
        {
            if (child->hasTagName ("TAKE"))
                s.takes.add (juce::File (child->getStringAttribute ("path")));
            else if (child->hasTagName ("BACKING"))
                s.backing = juce::File (child->getStringAttribute ("path"));
            else if (child->hasTagName ("COMP"))
                s.compState = juce::ValueTree::fromXml (*child);
        }

        return s;
    }

    //==========================================================================
    /** Where the standalone records its own .exe path so Link can launch it. */
    static juce::File getAppLocationFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("BenjaAudio")
                   .getChildFile ("Vocal Comp")
                   .getChildFile ("app-location.txt");
    }

    static void registerAppLocation (const juce::File& exe)
    {
        auto f = getAppLocationFile();
        f.getParentDirectory().createDirectory();
        f.replaceWithText (exe.getFullPathName());
    }

    static juce::File findRegisteredApp()
    {
        const juce::File exe (getAppLocationFile().loadFileAsString().trim());
        return exe.existsAsFile() ? exe : juce::File{};
    }
};
