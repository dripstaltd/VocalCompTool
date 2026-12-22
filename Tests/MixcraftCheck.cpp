#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>

template <typename T>
T* findControl (juce::Component& parent)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* c = dynamic_cast<T*> (child)) return c;
        if (auto* c = findControl<T> (*child)) return c;
    }
    return nullptr;
}

static void gesture (juce::Component& c, int x, int end)
{
    auto event = [&] (int at)
    {
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(),
            { (float) at, 17.0f }, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0,
            &c, &c, {}, { (float) x, 17.0f }, {}, 1, at != x);
    };
    c.mouseDown (event (x));
    if (end != x) c.mouseDrag (event (end));
    c.mouseUp (event (end));
}


struct Transport final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override { return info; }
    PositionInfo info;
};

// Pass a project path, vocal and music track numbers, and optionally a PNG preview path.
int main (int argc, char** argv)
{
    if (argc < 4) return 1;
    juce::ScopedJuceInitialiser_GUI gui;
    Transport transport;
    juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_VST3);
    VocalCompAudioProcessor p;
    p.setPlayHead (&transport);
    constexpr int rate = 48000, size = 512;
    p.prepareToPlay (rate, size);
    const auto clips = MixcraftProject::readClips (juce::File (juce::String::fromUTF8 (argv[1])));
    if (p.openMixcraftTracks (clips, std::atoi (argv[2]), std::atoi (argv[3])).failed()) return 2;
    if (p.getSaveTarget() != VocalCompAudioProcessor::SaveTarget::insert) return 3;
    auto& e = p.getCompEngine();
    const int lanes = e.getNumTakes();
    std::cout << lanes << " lanes at " << e.getBpm() << " bpm" << std::endl;
    int total = 0;
    for (int i = 0; i < lanes; ++i)
    {
        const auto& t = *e.getTake (i);
        std::vector<std::pair<double, double>> ranges;
        for (const auto& c : t.arrangement)
        {
            const double ms = c["startMs"];
            ranges.emplace_back (ms, ms + (double) c["lengthMs"]);
            ++total;
        }
        std::sort (ranges.begin(), ranges.end());
        for (size_t j = 1; j < ranges.size(); ++j)
            if (ranges[j].first < ranges[j-1].second - 0.1)
                std::cout << "Overlap in " << t.name << std::endl;
    }
    std::cout << total << " clips" << std::endl;
    juce::AudioBuffer<float> buffer (2, size);
    juce::MidiBuffer midi;
    buffer.clear();
    buffer.setSample (0, 0, 0.5f);
    transport.info.setIsPlaying (true);
    p.processBlock (buffer, midi);
    if (buffer.getSample (0, 0) != 0.5f) return 4;
    const auto& first = e.getTake (0)->audio;
    const auto pos = first.findMinMax (0, 0, first.getNumSamples()).getEnd();
    const auto* data = first.getReadPointer (0);
    const auto at = std::find (data, data + first.getNumSamples(), pos) - data;
    if (pos == 0 || at < size || at + size >= first.getNumSamples()) return 5;
    e.swipeSelect (0, at - size, at + size);
    transport.info.setTimeInSamples (at);
    p.processBlock (buffer, midi);
    if (buffer.getSample (0, 0) != pos) return 6;
    transport.info.setIsPlaying (false);
    p.setPreviewStartPosition (at);
    p.setPreviewPlaying (true);
    p.processBlock (buffer, midi);
    p.setPreviewPlaying (false);
    if (at < e.getBacking().audio.getNumSamples()
        && std::abs (buffer.getSample (0, 0) - pos - e.getBacking().audio.getSample (0, (int) at) * e.getBacking().gain) > 0.00001f)
        return 7;
    p.setLoopRange (at - size, at + size);
    p.setLoopEnabled (true);
    juce::MemoryBlock state;
    p.getStateInformation (state);
    p.setLoopRange (0, 0);
    p.setLoopEnabled (false);
    e.clearTakes();
    p.setStateInformation (state.getData(), (int) state.getSize());
    if (! p.isLoopEnabled() || p.getLoopStart() != at - size || p.getLoopEnd() != at + size) return 27;
    p.setLoopEnabled (false);
    transport.info.setIsPlaying (true);
    p.processBlock (buffer, midi);
    if (e.getNumTakes() != lanes || buffer.getSample (0, 0) != pos || ! e.hasBacking()) return 8;
    transport.info.setIsPlaying (false);
    p.processBlock (buffer, midi);
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
    auto* ruler = findControl<TimelineRuler> (*editor);
    auto* lane = findControl<TakeLaneComponent> (*editor);
    auto* comp = findControl<CompLaneComponent> (*editor);
    auto* backing = findControl<BackingLaneComponent> (*editor);
    auto* bar = findControl<TransportBar> (*editor);
    if (! ruler || ! lane || ! comp || ! backing || ! bar) return 11;
    auto key = [&] (int code) { return editor->keyPressed (juce::KeyPress (code, {}, 0)); };
    gesture (*ruler, 50, 50);
    const auto cue = p.getPreviewPosition();
    if (cue <= 0 || ! key (32) || ! p.isPreviewPlaying()) return 12;
    p.processBlock (buffer, midi);
    if (p.getPreviewPosition() != cue + size) return 13;
    gesture (*ruler, 100, 100);
    if (p.getPreviewPosition() <= cue || ! p.isPreviewPlaying()) return 14;
    key (32);
    if (p.isPreviewPlaying() || p.getPreviewPosition() != p.getPreviewStartPosition()) return 15;
    gesture (*lane, 350, 350);
    if (e.getNumRegions() != 1 || p.getPreviewPosition() <= cue) return 16;
    gesture (*backing, 400, 400);
    auto backingCue = p.getPreviewPosition();
    gesture (*comp, 400, 400);
    if (std::abs (p.getPreviewPosition() - backingCue) > 1) return 17;
    gesture (*ruler, 310, 100);
    const auto start = p.getLoopStart(), end = p.getLoopEnd();
    if (! p.isLoopEnabled() || end <= start || start != p.getPreviewPosition()) return 18;
    gesture (*lane, 385, 465);
    if (e.getNumRegions() != 2 || p.getLoopStart() != start || p.getLoopEnd() != end) return 19;
    p.setPreviewStartPosition (end - 37);
    key (32);
    p.processBlock (buffer, midi);
    if (p.getPreviewPosition() != start + size - 37) return 20;
    key (32);
    key ('L');
    if (p.isLoopEnabled()) return 21;
    comp->onLoopRegion (0);
    if (! p.isLoopEnabled() || p.getLoopStart() != e.getRegion (0).startSample) return 22;
    key (juce::KeyPress::escapeKey);
    if (p.hasLoopRange() || p.isLoopEnabled()) return 23;
    key (juce::KeyPress::homeKey);
    key (juce::KeyPress::rightKey);
    if (p.getPreviewPosition() != e.getRegion (0).startSample) return 24;
    gesture (*ruler, 100, 310);
    key ('F');
    std::cout << "PASS Space, seek, click vs swipe, loop, wrap, L, Esc and navigation" << std::endl;
    juce::Thread::sleep (60);
    juce::Timer::callPendingTimersSynchronously();
    auto* guide = findControl<GuidedTour> (*editor);
    auto* learn = findControl<LearnPanel> (*editor);
    if (! guide || ! learn || guide->getNumSteps() != 19) return 28;
    if (argc == 5)
    {
        auto image = editor->createComponentSnapshot (editor->getLocalBounds());
        juce::File dest (juce::String::fromUTF8 (argv[4]));
        if (! dest.hasFileExtension ("png") || dest.exists()) return 9;
        juce::FileOutputStream out (dest);
        if (! juce::PNGImageFormat().writeImageToStream (image, out)) return 10;
        editor->setSize (1080, 600);
        auto small = dest.getSiblingFile (dest.getFileNameWithoutExtension() + "-small.png");
        if (small.exists()) return 25;
        juce::FileOutputStream smallOut (small);
        if (! juce::PNGImageFormat().writeImageToStream (
                editor->createComponentSnapshot (editor->getLocalBounds()), smallOut)) return 26;
    }
    for (int step = 0; step < guide->getNumSteps(); ++step)
    {
        guide->start (step);
        if (! guide->isRunning()) return 29;
        editor->createComponentSnapshot (editor->getLocalBounds());
    }
    guide->finish();
    key (juce::KeyPress::F1Key);
    if (! learn->isVisible()) return 30;
    learn->close();
    std::cout << "PASS 19 guide steps, Learn and loop state recall" << std::endl;
    std::cout << "PASS input, host comp, preview, state recall" << std::endl;
    return 0;
}
