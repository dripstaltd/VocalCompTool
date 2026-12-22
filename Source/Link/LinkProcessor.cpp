#include "LinkProcessor.h"
#include "LinkEditor.h"

namespace
{
    const juce::String sessionFolderName ("Vocal Comp");
    const juce::String audioWildcard ("*.wav;*.aif;*.aiff;*.flac;*.mp3");

    juce::File getLastFolderFile()
    {
        return CompSession::getAppLocationFile().getSiblingFile ("link-last-folder.txt");
    }
}

//==============================================================================
VocalCompLinkProcessor::VocalCompLinkProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    formatManager.registerBasicFormats();

    const juce::File lastFolder (getLastFolderFile().loadFileAsString().trim());

    if (juce::File::isAbsolutePath (lastFolder.getFullPathName()) && lastFolder.isDirectory())
        takesFolder = lastFolder;

    startTimer (1000);
}

VocalCompLinkProcessor::~VocalCompLinkProcessor()
{
    stopTimer();
    loader.removeAllJobs (true, 5000);
}

//==============================================================================
void VocalCompLinkProcessor::prepareToPlay (double sampleRate, int)
{
    hostSampleRate.store (sampleRate);

    // Keep the cached comp at the host rate so playback stays sample-aligned
    if (compLoaded.load() && std::abs (compAudioRate - sampleRate) > 1.0 && loadedCompFile.existsAsFile())
        loadCompAsync (loadedCompFile);
}

bool VocalCompLinkProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == out;
}

void VocalCompLinkProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    int64_t position = 0;
    bool playing = false;

    if (auto* head = getPlayHead())
    {
        if (auto pos = head->getPosition())
        {
            if (auto samples = pos->getTimeInSamples())
                position = *samples;

            if (auto bpm = pos->getBpm())
                hostBpm.store (*bpm);

            if (auto ts = pos->getTimeSignature())
            {
                hostTsNum.store (ts->numerator);
                hostTsDen.store (ts->denominator);
            }

            playing = pos->getIsPlaying();
        }
    }

    playheadSample.store (position);
    hostPlaying.store (playing);

    if (! playComp.load() || ! compLoaded.load())
        return;

    if (replaceInput.load())
        buffer.clear();

    if (! playing)
        return;

    const juce::ScopedTryLock tl (compLock);

    if (! tl.isLocked())
        return;

    // The comp file is padded so its sample 0 is song start: host position maps 1:1
    const int numSamples = buffer.getNumSamples();
    const int64_t len = compAudio.getNumSamples();
    const int64_t startIdx = juce::jmax<int64_t> (0, position);
    const int64_t endIdx = juce::jmin (len, position + numSamples);

    if (endIdx <= startIdx)
        return;

    const int dest = (int) (startIdx - position);
    const int count = (int) (endIdx - startIdx);
    const float gain = compGain.load();

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.addFrom (ch, dest, compAudio, juce::jmin (ch, compAudio.getNumChannels() - 1),
                        (int) startIdx, count, gain);
}

double VocalCompLinkProcessor::getHostPlayheadSeconds() const noexcept
{
    return (double) playheadSample.load() / juce::jmax (1.0, hostSampleRate.load());
}

//==============================================================================
std::vector<VocalCompLinkProcessor::FolderEntry> VocalCompLinkProcessor::scanTakesFolder() const
{
    std::vector<FolderEntry> entries;

    if (! takesFolder.isDirectory())
        return entries;

    const auto sessionDir = takesFolder.getChildFile (sessionFolderName);
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    for (const auto& f : takesFolder.findChildFiles (juce::File::findFiles, includeSubfolders, audioWildcard))
    {
        if (f.isAChildOf (sessionDir))
            continue;

        FolderEntry e;
        e.file = f;
        e.modified = f.getLastModificationTime();

        if (std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f)); reader != nullptr)
            e.lengthSec = (double) reader->lengthInSamples / juce::jmax (1.0, reader->sampleRate);

        entries.push_back (e);
    }

    std::sort (entries.begin(), entries.end(),
               [] (const FolderEntry& a, const FolderEntry& b) { return a.modified > b.modified; });

    return entries;
}

//==============================================================================
juce::File VocalCompLinkProcessor::getSessionFile() const
{
    auto folder = takesFolder;

    if (! folder.isDirectory() && ! selectedTakes.isEmpty())
        folder = selectedTakes.getFirst().getParentDirectory();

    if (! folder.isDirectory())
        return {};

    const auto name = juce::File::createLegalFileName (sessionName.trim().isEmpty() ? juce::String ("Lead Vocal")
                                                                                     : sessionName.trim());
    return folder.getChildFile (sessionFolderName).getChildFile (name + CompSession::fileExtension);
}

juce::File VocalCompLinkProcessor::getCompFile() const
{
    const auto session = getSessionFile();

    if (session == juce::File{})
        return {};

    if (auto s = CompSession::load (session); s.has_value() && s->returnFile != juce::File{})
        return s->returnFile;

    return session.getSiblingFile (session.getFileNameWithoutExtension() + " - comp.wav");
}

juce::File VocalCompLinkProcessor::findVocalCompApp() const
{
    if (appOverride.existsAsFile())
        return appOverride;

    if (auto registered = CompSession::findRegisteredApp(); registered.existsAsFile())
        return registered;

    const auto programs = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory);

    for (auto candidate : { programs.getChildFile ("BenjaAudio/Vocal Comp/Vocal Comp.exe"),
                            programs.getChildFile ("Vocal Comp/Vocal Comp.exe") })
        if (candidate.existsAsFile())
            return candidate;

    return {};
}

void VocalCompLinkProcessor::setVocalCompApp (const juce::File& exe)
{
    appOverride = exe;
}

juce::String VocalCompLinkProcessor::openInVocalComp()
{
    if (selectedTakes.isEmpty())
        return "Select at least one take in the list first.";

    const auto app = findVocalCompApp();

    if (! app.existsAsFile())
        return "Couldn't find Vocal Comp.exe. Run Vocal Comp once (it registers itself) or use \"Locate Vocal Comp...\".";

    const auto file = getSessionFile();

    if (file == juce::File{})
        return "Choose the folder your takes are recorded into first.";

    CompSession s;

    // Keep the existing edit (regions, offsets) and comp version when re-opening
    if (auto existing = CompSession::load (file))
        s = std::move (*existing);

    s.name = sessionName;
    s.takes = selectedTakes;
    s.backing = backingFile;
    s.songOffsetSec = songOffsetSec;

    if (hostBpm.load() > 0.0)
    {
        s.bpm = hostBpm.load();
        s.timeSigNumerator = hostTsNum.load();
        s.timeSigDenominator = hostTsDen.load();
    }

    if (s.returnFile == juce::File{})
        s.returnFile = file.getSiblingFile (file.getFileNameWithoutExtension() + " - comp.wav");

    if (! s.save (file))
        return "Couldn't write the session file:\n" + file.getFullPathName();

    lastSessionModTime = file.getLastModificationTime();

    if (takesFolder.isDirectory())
    {
        getLastFolderFile().getParentDirectory().createDirectory();
        getLastFolderFile().replaceWithText (takesFolder.getFullPathName());
    }

    if (! app.startAsProcess ("--session \"" + file.getFullPathName() + "\""))
        return "Couldn't launch:\n" + app.getFullPathName();

    return {};
}

//==============================================================================
void VocalCompLinkProcessor::timerCallback()
{
    checkSessionForUpdates();
}

void VocalCompLinkProcessor::checkSessionForUpdates()
{
    const auto file = getSessionFile();

    if (! file.existsAsFile())
        return;

    const auto modTime = file.getLastModificationTime();

    if (modTime == lastSessionModTime)
        return;

    auto s = CompSession::load (file);

    if (! s.has_value())
        return; // mid-write; try again next tick

    lastSessionModTime = modTime;

    // Vocal Comp may have nudged the song position while lining up the backing
    songOffsetSec = s->songOffsetSec;

    if (s->compVersion != loadedCompVersion && s->returnFile.existsAsFile())
    {
        loadedCompVersion = s->compVersion;
        loadedCompWrittenAt = s->compWrittenAt;
        loadCompAsync (s->returnFile);
    }

    sendChangeMessage();
}

void VocalCompLinkProcessor::loadCompAsync (const juce::File& file)
{
    loadedCompFile = file;
    const double targetRate = hostSampleRate.load();

    loader.addJob ([this, file, targetRate]
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));

        if (reader == nullptr || reader->lengthInSamples <= 0)
            return;

        const int len = (int) reader->lengthInSamples;
        juce::AudioBuffer<float> source (2, len);
        reader->read (&source, 0, len, 0, true, true);

        juce::AudioBuffer<float> result;

        if (std::abs (reader->sampleRate - targetRate) > 1.0 && targetRate > 0.0)
        {
            const double ratio = reader->sampleRate / targetRate;
            const int destLen = juce::jmax (1, (int) std::llround ((double) len / ratio));
            result.setSize (2, destLen);

            for (int ch = 0; ch < 2; ++ch)
            {
                juce::LagrangeInterpolator interp;
                interp.process (ratio, source.getReadPointer (ch), result.getWritePointer (ch), destLen);
            }
        }
        else
        {
            result = std::move (source);
        }

        {
            const juce::ScopedLock sl (compLock);
            compAudio = std::move (result);
            compAudioRate = targetRate;
        }

        compLoaded.store (true);
        sendChangeMessage();
    });
}

double VocalCompLinkProcessor::getCompLengthSeconds() const noexcept
{
    const juce::ScopedLock sl (compLock);
    return compAudioRate > 0.0 ? (double) compAudio.getNumSamples() / compAudioRate : 0.0;
}

//==============================================================================
void VocalCompLinkProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement xml ("VOCALCOMP_LINK");
    xml.setAttribute ("takesFolder", takesFolder.getFullPathName());
    xml.setAttribute ("includeSubfolders", includeSubfolders);
    xml.setAttribute ("backing", backingFile.getFullPathName());
    xml.setAttribute ("sessionName", sessionName);
    xml.setAttribute ("songOffsetSec", songOffsetSec);
    xml.setAttribute ("playComp", playComp.load());
    xml.setAttribute ("replaceInput", replaceInput.load());
    xml.setAttribute ("compGain", (double) compGain.load());
    xml.setAttribute ("app", appOverride.getFullPathName());

    for (const auto& t : selectedTakes)
        xml.createNewChildElement ("TAKE")->setAttribute ("path", t.getFullPathName());

    copyXmlToBinary (xml, destData);
}

void VocalCompLinkProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml == nullptr || ! xml->hasTagName ("VOCALCOMP_LINK"))
        return;

    auto fileAttr = [&xml] (const char* name)
    {
        const auto path = xml->getStringAttribute (name);
        return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File{};
    };

    takesFolder = fileAttr ("takesFolder");
    includeSubfolders = xml->getBoolAttribute ("includeSubfolders", false);
    backingFile = fileAttr ("backing");
    sessionName = xml->getStringAttribute ("sessionName", "Lead Vocal");
    songOffsetSec = xml->getDoubleAttribute ("songOffsetSec", 0.0);
    playComp.store (xml->getBoolAttribute ("playComp", true));
    replaceInput.store (xml->getBoolAttribute ("replaceInput", false));
    compGain.store ((float) xml->getDoubleAttribute ("compGain", 1.0));
    appOverride = fileAttr ("app");

    selectedTakes.clear();
    for (auto* child : xml->getChildWithTagNameIterator ("TAKE"))
        selectedTakes.add (juce::File (child->getStringAttribute ("path")));

    // Force the timer to (re)load the session's comp on the next tick
    lastSessionModTime = {};
    loadedCompVersion = -1;
    sendChangeMessage();
}

//==============================================================================
juce::AudioProcessorEditor* VocalCompLinkProcessor::createEditor()
{
    return new VocalCompLinkEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VocalCompLinkProcessor();
}
