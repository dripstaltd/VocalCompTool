#include <iostream>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include "../Source/CompEngine.h"
#include "../Source/CompSession.h"
#include "../Source/MixcraftBridge.h"
#include "../Source/MixcraftProject.h"
#include "../Source/ARA/CompRanges.h"

namespace
{
    constexpr double testRate = 8000.0;

    /** Writes a mono WAV whose sample i == fn(i). */
    template <typename Fn>
    juce::File writeWav (const juce::File& file, int numSamples, Fn&& fn, int channels = 1,
                         const juce::StringPairArray& metadata = {})
    {
        juce::AudioBuffer<float> buffer (channels, numSamples);

        for (int ch = 0; ch < channels; ++ch)
            for (int i = 0; i < numSamples; ++i)
                buffer.setSample (ch, i, fn (i));

        file.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (
            wav.createWriterFor (new juce::FileOutputStream (file), testRate, (unsigned) channels, 32, metadata, 0));
        writer->writeFromAudioSampleBuffer (buffer, 0, numSamples);
        return file;
    }

    /** A minimal Mixcraft 9 project holding one ClpA chunk per clip. */
    struct TestClip { juce::String path; double startMs, lengthMs, offsetMs; int lane = 0; juce::String track; };

    juce::File writeMixcraftProject (const juce::File& file, const std::vector<TestClip>& clips, double bpm = 0)
    {
        juce::MemoryOutputStream body;
        body.write ("MXC3PROJ", 8);
        body.writeInt (4);
        body.writeInt (0);   // an unrelated chunk before the clips

        if (bpm > 0)
        {
            body.write ("Mark", 4);
            body.writeInt (384);
            body.writeRepeatedByte (0, 376);
            body.writeDouble (bpm);
        }
        for (const auto& c : clips)
        {
            if (c.track.isNotEmpty())
            {
                juce::MemoryBlock track (1304, true);
                c.track.copyToUTF8 (static_cast<char*> (track.getData()) + 8, 260);
                body.write ("TrkA", 4);
                body.writeInt ((int) track.getSize());
                body.write (track.getData(), track.getSize());
            }
            juce::MemoryBlock clip (1144, true);
            auto* p = static_cast<char*> (clip.getData());
            c.path.copyToUTF8 (p + 8, 260);
            std::memcpy (p + 536, &c.startMs, 8);
            std::memcpy (p + 544, &c.lengthMs, 8);
            std::memcpy (p + 552, &c.offsetMs, 8);
            std::memcpy (p + 960, &c.lane, 4);
            body.write ("ClpA", 4);
            body.writeInt ((int) clip.getSize());
            body.write (clip.getData(), clip.getSize());
        }

        juce::MemoryOutputStream out;
        out.write ("RIFF", 4);
        out.writeInt ((int) body.getDataSize());
        out << body.getMemoryBlock();
        file.replaceWithData (out.getData(), out.getDataSize());
        return file;
    }

    juce::AudioBuffer<float> readWav (const juce::File& file)
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> reader (wav.createReaderFor (file.createInputStream().release(), true));
        juce::AudioBuffer<float> buffer ((int) reader->numChannels, (int) reader->lengthInSamples);
        reader->read (&buffer, 0, (int) reader->lengthInSamples, 0, true, true);
        return buffer;
    }
}

//==============================================================================
class CompEngineTests : public juce::UnitTest
{
public:
    CompEngineTests() : juce::UnitTest ("CompEngine", "VocalComp") {}

    void runTest() override
    {
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("VocalComp Tests");
        dir.deleteRecursively();
        dir.createDirectory();

        const auto takeA = writeWav (dir.getChildFile ("take a.wav"), 4000, [] (int) { return 0.25f; });
        const auto takeB = writeWav (dir.getChildFile ("take b.wav"), 4000, [] (int) { return 0.5f; });
        const auto takeC = writeWav (dir.getChildFile ("take c.wav"), 4000, [] (int) { return 0.75f; });

        beginTest ("MX9 90 BPM scales timeline only");
        {
            const auto clips = MixcraftProject::readClips (writeMixcraftProject (dir.getChildFile ("Tempo.mx9"),
                { { takeA.getFullPathName(), 67200, 43646, 67047, 1, "Clean" } }, 90));
            expectEquals ((int) clips.size(), 1);
            if (! clips.empty())
            {
                expectEquals (clips.front().startMs, 89600.0);
                expectEquals (clips.front().offsetMs, 67047.0);
                expectEquals (clips.front().lengthMs, 43646.0);
            }
        }

        beginTest ("MX9 separate tracks, repeated clips, trim, gap, preview and recall");
        {
            auto clips = MixcraftProject::readClips (writeMixcraftProject (dir.getChildFile ("Lanes.mx9"), {
                {takeC.getFullPathName(), 50, 400, 0, 0, "Music"},
                {takeB.getFullPathName(), 100, 200, 0, 1, "Clean"},
                {takeA.getFullPathName(), 100, 100, 300, 0, {}},
                {takeA.getFullPathName(), 300, 100, 0, 0, {}},
                {takeC.getFullPathName(), 0, 400, 0, 0, "Wet"}
            }));
            CompEngine e;
            expect (e.importMixcraftTracks (clips, 2, 1, testRate).wasOk());
            expectEquals (e.getNumTakes(), 2);
            if (e.getNumTakes() == 2)
            {
                expectEquals (e.getTake (0)->name, juce::String ("Clean 1"));
                expectEquals (e.getTake (0)->audio.getSample (0, 2000), 0.f);
                expectEquals (e.getTake (0)->audio.getSample (0, 2400), 0.25f);
                expectEquals (e.getBacking().audio.getSample (0, 399), 0.f);
                e.swipeSelect (1, 800, 2400);
                CompEngine restored;
                restored.fromValueTree (juce::ValueTree::fromXml (e.toValueTree().toXmlString()), testRate * 2);
                juce::AudioBuffer<float> out (2, 100);
                out.clear();
                restored.render (out, 2400, 100);
                expectWithinAbsoluteError (out.getSample (0, 50), 0.5f, 0.001f);
                restored.addBacking (out, 2400, 100);
                expectWithinAbsoluteError (out.getSample (0, 50), 1.1f, 0.001f);
                clips.back().file = juce::File{};
                expect (e.importMixcraftTracks (clips, 3, 1, testRate).failed());
                expectEquals (e.getNumRegions(), 1);
            }
        }

        beginTest ("Swipe, keyboard assign, step and undo / redo");
        {
            CompEngine e;
            e.setCrossfadeSamples (0);
            expect (e.importTake (takeA, testRate) && e.importTake (takeB, testRate) && e.importTake (takeC, testRate));

            e.swipeSelect (0, 0, 2000);
            e.swipeSelect (1, 1000, 3000);
            expectEquals (e.getNumRegions(), 2);
            expectEquals (e.getActiveTakeAt (500), 0);
            expectEquals (e.getActiveTakeAt (1500), 1);

            expect (e.assignTakeAt (1500, 2));
            expectEquals (e.getActiveTakeAt (1500), 2);

            expect (e.stepTakeAt (1500, 1));   // wraps 2 -> 0, merges with the first region
            expectEquals (e.getNumRegions(), 1);
            expectEquals (e.getActiveTakeAt (2500), 0);

            e.undo();
            expectEquals (e.getActiveTakeAt (1500), 2);
            e.undo();
            expectEquals (e.getActiveTakeAt (1500), 1);
            e.redo();
            expectEquals (e.getActiveTakeAt (1500), 2);

            e.nudgeTakeOffsetMs (0, 10.0);
            expectEquals ((int) e.getTake (0)->offsetSamples, 80);
            e.undo();
            expectEquals ((int) e.getTake (0)->offsetSamples, 0);
        }

        beginTest ("Up / Down moves only the selected part");
        {
            CompEngine e;
            expect (e.importTake (takeA, testRate) && e.importTake (takeB, testRate) && e.importTake (takeC, testRate));

            e.swipeSelect (0, 0, 1000);
            e.swipeSelect (1, 1000, 2000);
            e.swipeSelect (2, 2000, 3000);
            e.swipeSelect (0, 1200, 1800);   // last defined part

            expect (e.stepSelectedPart (1));
            expectEquals (e.getActiveTakeAt (1500), 1);   // merges with its neighbour but stays selected
            expect (e.stepSelectedPart (1));
            expectEquals (e.getActiveTakeAt (1500), 2);
            expectEquals (e.getActiveTakeAt (1100), 1);   // neighbour keeps its take
            expectEquals (e.getActiveTakeAt (500), 0);

            e.selectRegion (e.getRegionIndexAt (500));
            expect (e.stepSelectedPart (-1));
            expectEquals (e.getActiveTakeAt (500), 2);
            expectEquals (e.getActiveTakeAt (1500), 2);

            e.removeRegion (e.getRegionIndexAt (500));
            expect (! e.stepSelectedPart (1));
        }

        beginTest ("Dragging a shared boundary moves both regions");
        {
            CompEngine e;
            e.importTake (takeA, testRate);
            e.importTake (takeB, testRate);
            e.swipeSelect (0, 0, 2000);
            e.swipeSelect (1, 2000, 4000);

            e.beginEdgeDrag();
            e.moveRegionEdge (1, true, 2500);
            expectEquals ((int) e.getRegion (0).endSample, 2500);
            expectEquals ((int) e.getRegion (1).startSample, 2500);

            e.moveRegionEdge (1, true, -100);   // clamped so the left region keeps a minimum length
            expect (e.getRegion (0).length() >= 64);

            e.undo();
            expectEquals ((int) e.getRegion (1).startSample, 2000);
        }

        beginTest ("Export pads to song start");
        {
            CompEngine e;
            e.setCrossfadeSamples (0);
            e.importTake (takeB, testRate);
            e.swipeSelect (0, 0, 4000);
            e.setSongOffsetSamples (400);

            const auto out = dir.getChildFile ("padded.wav");
            expect (e.exportComp (out, -e.getSongOffsetSamples()));

            const auto audio = readWav (out);
            expectEquals (audio.getNumSamples(), 4400);
            expectWithinAbsoluteError (audio.getSample (0, 399), 0.0f, 1.0e-4f);
            expectWithinAbsoluteError (audio.getSample (0, 400), 0.5f, 1.0e-4f);
            expectWithinAbsoluteError (audio.getSample (1, 4399), 0.5f, 1.0e-4f);
        }

        beginTest ("Backing follows the song offset and is not exported");
        {
            const auto backingFile = writeWav (dir.getChildFile ("backing.wav"), 8000,
                                               [] (int i) { return (float) i / 8000.0f; }, 2);
            CompEngine e;
            e.setCrossfadeSamples (0);
            e.importTake (takeA, testRate);
            expect (e.loadBacking (backingFile, testRate));
            e.setBackingGain (1.0f);
            e.setSongOffsetSamples (1000);

            juce::AudioBuffer<float> buf (2, 16);
            buf.clear();
            e.addBacking (buf, 0, 16);
            expectWithinAbsoluteError (buf.getSample (0, 0), 1000.0f / 8000.0f, 1.0e-4f);
            expectWithinAbsoluteError (buf.getSample (1, 15), 1015.0f / 8000.0f, 1.0e-4f);

            buf.clear();
            e.addBacking (buf, -1008, 16);   // straddles backing start: first 8 samples silent
            expectWithinAbsoluteError (buf.getSample (0, 7), 0.0f, 1.0e-6f);
            expectWithinAbsoluteError (buf.getSample (0, 8), 0.0f, 1.0e-4f);
            expectWithinAbsoluteError (buf.getSample (0, 9), 1.0f / 8000.0f, 1.0e-4f);

            expectEquals ((int) e.getPlaybackLengthSamples(), 7000);

            e.swipeSelect (0, 0, 100);
            const auto out = dir.getChildFile ("no-backing.wav");
            e.exportComp (out);
            expectWithinAbsoluteError (readWav (out).getSample (0, 50), 0.25f, 1.0e-4f);
        }

        beginTest ("Beat snapping is relative to song start");
        {
            CompEngine e;
            e.importTake (takeA, testRate);
            e.setTempo (120.0, 4);                // 0.5 s per beat = 4000 samples
            e.setSongOffsetSamples (1000);
            expectEquals ((int) e.snapToBeat (2900), 3000);   // song 3900 -> beat at song 4000
            expectEquals ((int) e.snapToBeat (500), -1000);   // song 1500 -> song 0
        }

        beginTest ("BWF timestamps place takes and set song position");
        {
            juce::StringPairArray metaA, metaB;
            metaA.set (juce::WavAudioFormat::bwavTimeReference, "16000");
            metaB.set (juce::WavAudioFormat::bwavTimeReference, "16800");
            const auto a = writeWav (dir.getChildFile ("bwf a.wav"), 2000, [] (int) { return 0.1f; }, 1, metaA);
            const auto b = writeWav (dir.getChildFile ("bwf b.wav"), 2000, [] (int) { return 0.1f; }, 1, metaB);

            CompEngine e;
            e.importTake (a, testRate);
            e.importTake (b, testRate);
            expect (e.applyTimestampAlignment());
            expectEquals ((int) e.getTake (0)->offsetSamples, 0);
            expectEquals ((int) e.getTake (1)->offsetSamples, 800);
            expectEquals ((int) e.getSongOffsetSamples(), 16000);
        }

        beginTest ("Mixcraft project gives clip positions, including for edited copies");
        {
            const auto project = writeMixcraftProject (dir.getChildFile ("Song.mx9"), {
                { "C:\\Music\\Song\\02 CLEAN [5008].wav", 67200.0, 43646.0, 67047.0, 3 },
                { "C:\\Music\\Song\\03 TotalMix Wet [5243].wav", 26044.5, 26372.0, 0.0, 1 },
                { "C:\\Users\\Me\\Desktop\\TENSIONS.mp3", 0.0, 172872.0, 0.0, 0 } });

            const auto clips = MixcraftProject::readClips (project);
            expectEquals ((int) clips.size(), 3);
            expectEquals (clips[0].lane, 3);
            expect (clips[2].isAbove (clips[1]) && clips[1].isAbove (clips[0]));

            const auto* trimmed = MixcraftProject::findClip (clips, juce::File ("C:\\Music\\Song\\02 CLEAN [5008].wav"));
            expect (trimmed != nullptr);
            expectWithinAbsoluteError (trimmed->fileStartMs(), 153.0, 1.0e-9);

            const auto* copy = MixcraftProject::findClip (clips, juce::File ("C:\\Music\\Song\\03 TotalMix Wet [5243] 2.wav"));
            expect (copy != nullptr && copy == &clips[1]);

            const auto* backing = MixcraftProject::findClip (clips, juce::File ("D:\\Elsewhere\\TENSIONS.mp3"));
            expect (backing != nullptr && backing == &clips[2]);

            expect (MixcraftProject::findClip (clips, juce::File ("C:\\Music\\Song\\other take.wav")) == nullptr);
            expect (MixcraftProject::readClips (takeA).empty());

            CompEngine e;
            e.importTake (takeA, testRate);
            e.importTake (takeB, testRate);
            e.placeTakes ({ 0, 800 }, 16000);
            expectEquals ((int) e.getTake (1)->offsetSamples, 800);
            expectEquals ((int) e.getSongOffsetSamples(), 16000);
            expect (! e.canUndo());

            e.reorderTakes ({ 1, 0 });
            expect (e.getTake (0)->file == takeB);
            expectEquals ((int) e.getTake (0)->offsetSamples, 800);
            expect (e.getTake (0)->colour == CompEngine::laneColour (0));

            e.swipeSelect (0, 0, 100);
            e.reorderTakes ({ 1, 0 });
            expect (e.getTake (0)->file == takeB);
        }

        beginTest ("State round trip keeps regions, backing and tempo");
        {
            CompEngine e;
            e.importTake (takeA, testRate);
            e.importTake (takeB, testRate);
            e.swipeSelect (1, 100, 900);
            e.setTempo (95.0, 3);
            e.setSongOffsetSamples (1234);
            e.loadBacking (dir.getChildFile ("backing.wav"), testRate);

            CompEngine restored;
            restored.fromValueTree (e.toValueTree(), testRate);
            expectEquals (restored.getNumTakes(), 2);
            expectEquals (restored.getNumRegions(), 1);
            expectEquals (restored.getActiveTakeAt (500), 1);
            expectEquals ((int) restored.getSongOffsetSamples(), 1234);
            expectEquals (restored.getTimeSigNumerator(), 3);
            expect (restored.hasBacking());

            CompEngine resampled;
            resampled.fromValueTree (e.toValueTree(), testRate * 2.0);
            expectEquals ((int) resampled.getRegion (0).startSample, 200);
            expectEquals ((int) resampled.getSongOffsetSamples(), 2468);
        }

        beginTest ("Session file round trip and command-line parsing");
        {
            const auto sessionFile = dir.getChildFile ("Vocal Comp").getChildFile ("Lead Vocal.vcsession");

            CompSession s;
            s.name = "Lead Vocal";
            s.takes = { takeA, takeB };
            s.backing = dir.getChildFile ("backing.wav");
            s.returnFile = sessionFile.getSiblingFile ("Lead Vocal - comp.wav");
            s.songOffsetSec = 12.5;
            s.bpm = 128.0;
            s.timeSigNumerator = 3;
            s.compVersion = 4;
            s.compState = juce::ValueTree ("COMP").setProperty ("bpm", 128.0, nullptr);
            expect (s.save (sessionFile));

            auto loaded = CompSession::load (sessionFile);
            expect (loaded.has_value());
            expectEquals (loaded->takes.size(), 2);
            expect (loaded->takes[1] == takeB);
            expect (loaded->backing == s.backing);
            expectEquals (loaded->songOffsetSec, 12.5);
            expectEquals (loaded->timeSigNumerator, 3);
            expectEquals (loaded->compVersion, 4);
            expect (loaded->compState.hasType ("COMP"));

            const auto cmd = "\"C:\\Program Files\\Vocal Comp\\Vocal Comp.exe\" --session \""
                           + sessionFile.getFullPathName() + "\"";
            expect (MixcraftBridge::sessionFromCommandLine (cmd) == sessionFile);
            expect (MixcraftBridge::audioFilesFromCommandLine (cmd).isEmpty());

            const auto mixcraftCmd = "\"" + takeA.getFullPathName() + "\"";
            expect (MixcraftBridge::audioFilesFromCommandLine (mixcraftCmd).getFirst() == takeA);
            expect (MixcraftBridge::sessionFromCommandLine (mixcraftCmd) == juce::File{});
        }

        dir.deleteRecursively();
    }
};

static CompEngineTests compEngineTests;

//==============================================================================
class AraCompRangesTests : public juce::UnitTest
{
public:
    AraCompRangesTests() : juce::UnitTest ("ARA comp ranges", "VocalComp") {}

    void runTest() override
    {
        using namespace vcara;

        beginTest ("ARA: span list maths");
        {
            SpanList list { { 4.0, 6.0 }, { 0.0, 1.0 }, { 0.5, 2.0 }, { 3.0, 3.0 } };
            normalise (list);
            expect (list == SpanList { { 0.0, 2.0 }, { 4.0, 6.0 } });

            expect (unite (list, { 2.0, 4.0 }) == SpanList { { 0.0, 6.0 } });
            expect (subtract (list, { 1.0, 5.0 }) == SpanList { { 0.0, 1.0 }, { 5.0, 6.0 } });
            expect (intersect (list, { 1.5, 4.5 }) == SpanList { { 1.5, 2.0 }, { 4.0, 4.5 } });
            expect (complement (list, { -1.0, 7.0 }) == SpanList { { -1.0, 0.0 }, { 2.0, 4.0 }, { 6.0, 7.0 } });
            expect (shifted (list, 10.0) == SpanList { { 10.0, 12.0 }, { 14.0, 16.0 } });
        }

        beginTest ("ARA: crossfades between takes always sum to one");
        {
            constexpr int n = 400;
            std::vector<float> a ((size_t) n, 0.0f), b ((size_t) n, 0.0f);

            accumulateEnvelope (a.data(), n, 0, 0, 200, 20);    // take A ends at 200
            accumulateEnvelope (b.data(), n, 0, 200, 400, 20);  // take B starts at 200

            bool sumsToOne = true;

            for (int i = 20; i < 380; ++i)
                sumsToOne = sumsToOne && std::abs (a[(size_t) i] + b[(size_t) i] - 1.0f) < 1.0e-5f;

            expect (sumsToOne);
            expectEquals (a[100], 1.0f);
            expectEquals (b[100], 0.0f);
            expectWithinAbsoluteError (a[200], 0.5f, 1.0e-5f);

            std::vector<float> hard ((size_t) n, 0.0f);
            accumulateEnvelope (hard.data(), n, 100, 150, 250, 0);  // block starts at sample 100
            expectEquals (hard[49], 0.0f);
            expectEquals (hard[50], 1.0f);
            expectEquals (hard[149], 1.0f);
            expectEquals (hard[150], 0.0f);
        }

        beginTest ("ARA: clicking finds the bit between comp edges");
        {
            const std::vector<Segment> segments { { { 0.0, 2.0 }, 0 }, { { 2.0, 5.0 }, 1 }, { { 5.0, 8.0 }, 0 } };

            expect (bitAround (segments, 3.0, { 0.0, 8.0 }) == Span { 2.0, 5.0 });
            expect (bitAround (segments, 2.0, { 0.0, 8.0 }) == Span { 2.0, 5.0 });
            expect (bitAround (segments, 6.0, { 0.0, 7.0 }) == Span { 5.0, 7.0 });
            expect (bitAround (segments, 1.0, { 0.5, 8.0 }) == Span { 0.5, 2.0 });
        }

        beginTest ("ARA: finding bits and joins");
        {
            const std::vector<Segment> segments { { { 1.0, 2.0 }, 0 }, { { 2.0, 5.0 }, 1 }, { { 6.0, 8.0 }, 0 } };

            expectEquals (segmentAt (segments, 1.5), 0);
            expectEquals (segmentAt (segments, 2.0), 1);
            expectEquals (segmentAt (segments, 5.5), -1);
            expectEquals (segmentAt (segments, 0.5), -1);

            expectEquals (nextEdge (segments, 2.0, +1, -1.0), 5.0);
            expectEquals (nextEdge (segments, 2.0, -1, -1.0), 1.0);
            expectEquals (nextEdge (segments, 8.0, +1, -1.0), -1.0);
            expectEquals (nextEdge (segments, 0.5, -1, 0.0), 0.0);

            double edge = 0.0;
            expect (edgeNear (segments, 4.96, 0.05, edge));
            expectEquals (edge, 5.0);
            expect (! edgeNear (segments, 3.5, 0.05, edge));
        }

        beginTest ("ARA: dragging a join");
        {
            const std::vector<Segment> segments { { { 0.0, 2.0 }, 0 }, { { 2.0, 5.0 }, 1 }, { { 6.0, 8.0 }, 2 } };

            auto move = planEdgeMove (segments, 2.0, 3.0);   // right: take 1 (left side) grows
            expectEquals (move.take, 0);
            expect (move.span == Span { 2.0, 3.0 });

            move = planEdgeMove (segments, 2.0, 1.5);        // left: take 2 (right side) grows
            expectEquals (move.take, 1);
            expect (move.span == Span { 1.5, 2.0 });

            move = planEdgeMove (segments, 2.0, 7.0);        // clamped at the next join
            expect (move.span == Span { 2.0, 5.0 });

            move = planEdgeMove (segments, 2.0, -3.0);       // clamped at the previous join
            expect (move.span == Span { 0.0, 2.0 });

            move = planEdgeMove (segments, 5.0, 5.5);        // silence after take 2: take 2 grows into it
            expectEquals (move.take, 1);
            move = planEdgeMove (segments, 6.0, 5.5);        // take 3 grows back into the gap
            expectEquals (move.take, 2);
            move = planEdgeMove (segments, 5.0, 4.0);        // the gap grows over take 2
            expectEquals (move.take, -1);
        }

        beginTest ("ARA: Up / Down picks the next take that has singing");
        {
            const auto all = [] (int) { return true; };
            const auto notTake2 = [] (int t) { return t != 1; };

            expectEquals (cycleTake (0, 3, +1, all), 1);
            expectEquals (cycleTake (2, 3, +1, all), 0);
            expectEquals (cycleTake (0, 3, -1, all), 2);
            expectEquals (cycleTake (0, 3, +1, notTake2), 2);
            expectEquals (cycleTake (-1, 3, +1, all), 0);
            expectEquals (cycleTake (-1, 3, -1, all), 2);
            expectEquals (cycleTake (0, 1, +1, all), -1);
            expectEquals (cycleTake (0, 0, +1, all), -1);
        }
    }
};

static AraCompRangesTests araCompRangesTests;

//==============================================================================
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    if (argc == 4)
    {
        const auto clips = MixcraftProject::readClips (juce::File (juce::String::fromUTF8 (argv[1])));
        CompEngine engine;
        int previous = -1;
        for (auto& clip : clips)
            if (clip.track != previous)
            {
                std::cout << clip.track << " " << clip.trackName << " " << clip.file.getFileName() << std::endl;
                previous = clip.track;
            }
        const auto result = engine.importMixcraftTracks (clips, std::atoi (argv[2]), std::atoi (argv[3]), 48000);
        std::cout << result.getErrorMessage() << " lanes " << engine.getNumTakes()
                  << " backing " << engine.getBacking().file.getFileName() << std::endl;
        for (int i = 0; i < engine.getNumTakes(); ++i)
        {
            const auto& take = *engine.getTake (i);
            std::cout << take.name << " clips " << take.arrangement.getNumChildren()
                      << " peak " << take.audio.getMagnitude (0, take.audio.getNumSamples()) << std::endl;
        }
        return result.failed() ? 1 : 0;
    }
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("VocalComp");

    int failures = 0;

    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        const auto* r = runner.getResult (i);
        failures += r->failures;
        std::cout << (r->failures == 0 ? "  ok    " : "  FAIL  ") << r->subcategoryName
                  << "  (" << r->passes << " checks)" << std::endl;

        for (const auto& message : r->messages)
            std::cout << "        " << message << std::endl;
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED: " + std::to_string (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
