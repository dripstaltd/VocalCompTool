#include "../Source/PluginProcessor.h"
#include <iostream>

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
    juce::MemoryBlock state;
    p.getStateInformation (state);
    e.clearTakes();
    p.setStateInformation (state.getData(), (int) state.getSize());
    transport.info.setIsPlaying (true);
    p.processBlock (buffer, midi);
    if (e.getNumTakes() != lanes || buffer.getSample (0, 0) != pos || ! e.hasBacking()) return 8;
    if (argc == 5)
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        auto image = editor->createComponentSnapshot (editor->getLocalBounds());
        juce::File dest (juce::String::fromUTF8 (argv[4]));
        if (! dest.hasFileExtension ("png") || dest.exists()) return 9;
        juce::FileOutputStream out (dest);
        if (! juce::PNGImageFormat().writeImageToStream (image, out)) return 10;
    }
    std::cout << "PASS input, host comp, preview, state recall" << std::endl;
    return 0;
}
